@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "build=%~dp0..\..\build\windows-amd64"
if not "%~1"=="" set "build=%~f1"
if not exist "%build%\BlackBoxInterp.exe" exit /b 1
set "work=%TEMP%\bbcp-amd64-check-%RANDOM%-%RANDOM%"
mkdir "%work%" || exit /b 1
(
    echo ConsCompiler.Compile^('%~dp0','Amd64Check.cp'^)
    echo WinAmd64Check.Run
    echo Kernel.Quit^(0^)
) > "%work%\check.in"
"%build%\BlackBoxInterp.exe" < "%work%\check.in" > "%work%\check.log" 2>&1
if errorlevel 1 goto failed
findstr /c:"error detected" /c:"errors detected" /c:"command error:" /c:"file not found:" /c:"path not found:" /c:"file open error:" "%work%\check.log" >nul
if errorlevel 2 goto failed
if not errorlevel 1 goto failed
findstr /x /c:"Windows amd64 ABI checks passed" "%work%\check.log" >nul || goto failed
type "%work%\check.log"
rmdir /s /q "%work%"
exit /b 0

:failed
type "%work%\check.log" 1>&2
echo Windows amd64 ABI checks failed. Working files: "%work%" 1>&2
exit /b 1
