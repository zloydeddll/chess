@echo off
setlocal
set "TOOL=C:\Program Files (x86)\Steam\steamapps\common\DayZ Tools\Bin\ImageToPAA\ImageToPAA.exe"
if not "%~1"=="" set "TOOL=%~1"
if not exist "%TOOL%" (
  echo ImageToPAA not found. Pass its full path as the first argument.
  exit /b 1
)
if not exist "%~dp0..\source\textures\*_co.tga" (
  echo No source TGA textures found.
  exit /b 1
)
for %%F in ("%~dp0..\source\textures\*_co.tga" "%~dp0..\source\textures\*_ca.tga") do if exist "%%~fF" (
  "%TOOL%" "%%~fF" "%~dp0..\FieldChess\data\%%~nF.paa"
  if errorlevel 1 exit /b 1
)
