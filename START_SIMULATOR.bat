@echo off
cd /d "%~dp0"
title ARCTON EXV-100B Simulator Launcher
set "NODE_EXE=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\node\bin\node.exe"
if not exist "%NODE_EXE%" (
  for /f "delims=" %%N in ('where node.exe 2^>nul') do if not defined NODE_FOUND set "NODE_FOUND=%%N"
)
if defined NODE_FOUND set "NODE_EXE=%NODE_FOUND%"
if not exist "%NODE_EXE%" (
  echo Node.js nahi mila. Is window ka screenshot bhejo.
  pause
  exit /b 1
)
if not exist "%~dp0simulator\build\arcton_sim.exe" (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0simulator\build_simulator.ps1"
  if errorlevel 1 (
    echo Simulator build fail hua. Is window ka screenshot bhejo.
    pause
    exit /b 1
  )
)
start "ARCTON Simulator Server" /min "%NODE_EXE%" "%~dp0simulator\simulator_server.js"
exit /b 0
