@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not "%~3"=="" goto usage
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" goto archok
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" goto archok
goto usage

:archok
set "repo=%~dp0"
set "output=%repo%build\windows-amd64"
if not "%~1"=="" set "output=%~f1"
if exist "%output%" (
    echo Output path already exists: "%output%" 1>&2
    exit /b 1
)
set "nativeSeed=%~f2"
if not "%nativeSeed%"=="" if not exist "%nativeSeed%\BlackBoxInterp.exe" goto usage
set "work=%TEMP%\bbcp-amd64-%RANDOM%-%RANDOM%"
mkdir "%work%" || exit /b 1
pushd "%work%" || exit /b 1
set "subsystems=Win System Std Cons Text Fig Form Dev Comm Obx Sql Paket Mdi"
set "legacySubsystems=Com Comm Ctl Dev Form Ole Sql Std System Text Win Cons Mdi Fig Obx Paket"
set "runtime=Kernel+ Utf WinKernel Files WinEnv WinFiles"
set "resources=1 BlackBox.res 1 Applogo.ico 2 Doclogo.ico 3 SFLogo.ico 4 CFLogo.ico 5 DtyLogo.ico 6 folderimg.ico 7 openimg.ico 8 leafimg.ico 1 Move.cur 2 Copy.cur 3 Link.cur 4 Pick.cur 5 Stop.cur 6 Hand.cur 7 Table.cur"

mkdir stage1 || goto failed
if not "%nativeSeed%"=="" goto existingSeed

echo Building the first amd64 compiler with the i686 seed
call :sources . i686 || goto failed
copy /y "%repo%dev0.exe" dev0.exe >nul || goto failed
rem The packed Windows seed contains the i686 compiler and the amd64 backend.
rem Build the PE32+ linker as a native i686 module before overlaying Mod64.
(
    echo DevCompiler.CompileSubs @Win %legacySubsystems%
    echo Kernel.Quit^(0^)
) > host.in
dev0.exe /BB_PACKED_FIRST < host.in > host.log 2>&1
if errorlevel 1 goto failed
call :checkLog host.log || goto failed
if not exist Dev\Code\Linker1.ocf goto failed
call :sources . || goto failed
(
    echo DevLibrarian.EnableDevLib^('stage1','Mod'^)
    echo DevCompiler64.InitLogMarks
    echo DevCompiler64.CompileSubs @Win %subsystems%
    echo DevLinker1.LinkPeExe64 dos 'stage1/BlackBoxInterp.exe' := %runtime% StdLoader WinIntLoader
    echo Kernel.Quit^(0^)
) > stage1.in
rem Prefer the freshly compiled compiler and linker modules over the packed copies.
dev0.exe < stage1.in > stage1.log 2>&1
if errorlevel 1 goto failed
call :checkLog stage1.log || goto failed
if not exist stage1\BlackBoxInterp.exe goto failed
goto nativeBuild

:existingSeed
echo Using an existing amd64 compiler
copy /y "%nativeSeed%\BlackBoxInterp.exe" stage1\BlackBoxInterp.exe >nul || goto failed
for %%S in (%subsystems%) do (
    if exist "%nativeSeed%\%%S\Code\." call :copyTree "%nativeSeed%\%%S\Code" "stage1\%%S\Code" || goto failed
    if exist "%nativeSeed%\%%S\Sym\." call :copyTree "%nativeSeed%\%%S\Sym" "stage1\%%S\Sym" || goto failed
)

:nativeBuild
echo Rebuilding with the native Windows amd64 compiler
call :sources stage1 || goto failed
cd stage1 || goto failed
mkdir stage2 || goto failed
(
    echo DevLibrarian.EnableDevLib^('stage2','Mod'^)
    echo DevCompiler64.InitLogMarks
    echo DevCompiler64.CompileSubs @Win %subsystems%
    echo DevLinker1.LinkPeExe64 dos 'stage2/BlackBoxInterp.exe' := %runtime% StdLoader WinIntLoader
    echo DevLinker1.LinkPeExe64 'stage2/BlackBox.exe' := %runtime% WinGui StdLoader WinLoader %resources%
    echo DevLinker1.LinkPeExe64 'stage2/BlackBoxMDI.exe' := %runtime% WinGui StdLoader MdiLoader %resources%
    echo Kernel.Quit^(0^)
) > stage2.in
BlackBoxInterp.exe < stage2.in > stage2.log 2>&1
if errorlevel 1 goto failed
call :checkLog stage2.log || goto failed
for %%E in (BlackBoxInterp BlackBox BlackBoxMDI) do if not exist stage2\%%E.exe goto failed
call :sources stage2 || goto failed
(
    echo StdLog.String^('Windows amd64 bootstrap ok'^)
    echo Kernel.Quit^(0^)
) > check.in
stage2\BlackBoxInterp.exe < check.in > check.log 2>&1
if errorlevel 1 goto failed
findstr /c:"Windows amd64 bootstrap ok" check.log >nul || goto failed

mkdir "%output%" || goto failed
call :copyTree stage2 "%output%" || goto failed
popd
rmdir /s /q "%work%"
echo Windows amd64 build written to "%output%"
exit /b 0

:sources
set "sourceSubsystems=%subsystems%"
if "%~2"=="i686" set "sourceSubsystems=%legacySubsystems%"
for %%S in (%sourceSubsystems%) do (
    call :copyTree "%repo%%%S\Mod" "%~1\%%S\Mod" || exit /b 1
    if not "%~2"=="i686" if exist "%repo%%%S\Mod64\." call :copyTree "%repo%%%S\Mod64" "%~1\%%S\Mod" || exit /b 1
    for %%D in (Rsrc Docu) do (
        if exist "%repo%%%S\%%D\." call :copyTree "%repo%%%S\%%D" "%~1\%%S\%%D" || exit /b 1
    )
)
call :copyTree "%repo%Docu" "%~1\Docu" || exit /b 1
copy /y "%repo%version.txt" "%~1\version.txt" >nul
exit /b %errorlevel%

:copyTree
if not exist "%~2\." mkdir "%~2" || exit /b 1
xcopy "%~1\*" "%~2" /e /i /q /y >nul
exit /b %errorlevel%

:checkLog
type "%~1"
findstr /c:"error detected" /c:"errors detected" /c:"command error:" /c:"sourcefile for " /c:"TRAP REPORT" "%~1" >nul
if errorlevel 2 exit /b 1
if errorlevel 1 exit /b 0
exit /b 1

:failed
if exist "%work%\host.log" type "%work%\host.log" 1>&2
if exist "%work%\stage1.log" type "%work%\stage1.log" 1>&2
if exist "%work%\stage1\stage2.log" type "%work%\stage1\stage2.log" 1>&2
if exist "%work%\stage1\check.log" type "%work%\stage1\check.log" 1>&2
popd
echo Windows amd64 build failed. Working files: "%work%" 1>&2
exit /b 1

:usage
echo Usage on Windows x64: %~nx0 [new-output-directory] [native-seed-directory] 1>&2
exit /b 1
