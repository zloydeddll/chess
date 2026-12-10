@echo off
setlocal
if not exist P:\ (
  echo P: is not mounted. Mount the DayZ Tools Workdrive first.
  exit /b 1
)
if not exist "%~dp0..\FieldChess\config.cpp" (
  echo Cannot find FieldChess\config.cpp in the repository.
  exit /b 1
)
xcopy "%~dp0..\FieldChess" "P:\FieldChess\" /E /I /Y /Q
exit /b %errorlevel%

