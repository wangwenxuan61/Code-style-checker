@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"

set "EXE=%~dp0shitcheck.exe"
if not exist "%EXE%" set "EXE=%~dp0build\Release\shitcheck.exe"
if not exist "%EXE%" set "EXE=%~dp0build\shitcheck.exe"
if not exist "%EXE%" set "EXE=%~dp0cmake-build-debug\shitcheck.exe"
if not exist "%EXE%" set "EXE=%~dp0cmake-build-release\shitcheck.exe"
if not exist "%EXE%" set "EXE=%~dp0out\build\x64-Release\shitcheck.exe"
if not exist "%EXE%" set "EXE=%~dp0out\build\x64-Debug\shitcheck.exe"

if not exist "%EXE%" (
  echo Cannot find shitcheck executable.
  echo Expected one of:
  echo   %~dp0shitcheck.exe
  echo   %~dp0build\Release\shitcheck.exe
  echo   %~dp0build\shitcheck.exe
  echo   %~dp0cmake-build-debug\shitcheck.exe
  echo   %~dp0cmake-build-release\shitcheck.exe
  echo   %~dp0out\build\x64-Release\shitcheck.exe
  echo   %~dp0out\build\x64-Debug\shitcheck.exe
  echo.
  echo If you downloaded source code only, please download the prebuilt Release package from GitHub Releases.
  pause
  exit /b 1
)

for /f "usebackq delims=" %%I in (`powershell -NoProfile -ExecutionPolicy Bypass -Command "Add-Type -AssemblyName System.Windows.Forms; $dlg=New-Object System.Windows.Forms.FolderBrowserDialog; $dlg.Description='Select the project folder to scan'; $dlg.ShowNewFolderButton=$false; if($dlg.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK){ $dlg.SelectedPath }"`) do set "TARGET=%%I"

if "%TARGET%"=="" (
  echo No folder selected. Exiting.
  pause
  exit /b 1
)

set "REPORT=%TARGET%\shitcheck-report.json"
set "REPORT_MD=%TARGET%\shitcheck-report.md"
echo.
echo Scanning: %TARGET%
echo Output JSON: %REPORT%
echo Output MD:   %REPORT_MD%
echo.

"%EXE%" scan "%TARGET%" --json "%REPORT%" --md "%REPORT_MD%"
set "CODE=%ERRORLEVEL%"

echo.
if %CODE%==0 (
  echo Scan completed successfully.
  echo Report file: %REPORT%
  echo Report file: %REPORT_MD%
) else (
  echo Scan failed with exit code: %CODE%
)
echo.
pause
exit /b %CODE%
