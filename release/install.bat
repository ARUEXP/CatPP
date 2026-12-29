@echo off
setlocal EnableExtensions
set "CATPP_SRC=%~dp0"
if "%CATPP_SRC:~-1%"=="\" set "CATPP_SRC=%CATPP_SRC:~0,-1%"
set "CATPP_SELF=%~f0"
if defined CATPP_TARGET_DIR (
    set "DST=%CATPP_TARGET_DIR%"
) else (
    set "DST=%ProgramFiles%\CatPP"
)
set "EXE=%DST%\CatPP.exe"

set "PS_EXE="
where pwsh >nul 2>&1 && set "PS_EXE=pwsh"
if not defined PS_EXE where powershell >nul 2>&1 && set "PS_EXE=powershell"

if "%CATPP_NO_ELEVATE%"=="1" goto :main
if "%CATPP_CHECK_ONLY%"=="1" goto :main
net session >nul 2>&1
if errorlevel 1 (
    echo Requesting administrator permission to install CatPP to Program Files...
    if defined PS_EXE (
        %PS_EXE% -NoProfile -Command "Start-Process -FilePath $env:CATPP_SELF -Verb RunAs"
    ) else (
        echo [error] Please right-click install.bat and choose "Run as administrator".
        goto :done_err
    )
    exit /b 0
)

:main
if "%CATPP_CHECK_ONLY%"=="1" goto :check_only
goto :start_install

:check_only
call :ensure_toolchains 1
exit /b %errorlevel%

:start_install

echo CatPP Portable Installer / Updater
echo   Source : %CATPP_SRC%
echo   Target : %DST%
echo.

if not exist "%CATPP_SRC%\CatPP.exe" (
    echo [error] CatPP.exe not found in %CATPP_SRC%
    set "EC=1"
    goto :done
)

:wait_proc
call :is_catpp_running
if errorlevel 1 (
    echo [wait] CatPP is currently running from %DST%.
    if "%CATPP_NO_PAUSE%"=="1" (
        set "EC=2"
        goto :done
    )
    set /p "_=Close CatPP and press Enter to retry..."
    goto :wait_proc
)

rem 1. Create target folder and copy only new or changed files
if not exist "%DST%" mkdir "%DST%" >nul 2>&1
set "SELF_NAME=%~nx0"
for /f "delims=" %%F in ('dir /b /s /a-d "%CATPP_SRC%" 2^>nul') do call :copy_one "%%F"

if "%CATPP_SKIP_INTEGRATION%"=="1" (
    echo.
    echo Done ^(files only^).
    goto :maybe_toolchain
)

rem 2. Create/update Start Menu and Taskbar shortcuts + RustyFiles dock-pins.json
if defined PS_EXE (
    call :update_integration
) else (
    echo   [warn]    Skipping shortcuts/dock pin ^(PowerShell not found^).
)

:maybe_toolchain
if "%CATPP_SKIP_TOOLCHAIN%"=="1" goto :done_ok
call :ensure_toolchains 0
if errorlevel 1 (
    echo.
    echo [warn] CatPP was installed, but MinGW-w64 or CMake setup needs attention.
    set "EC=4"
    goto :done
)

:done_ok
echo.
echo CatPP installed/updated at %DST%
if not "%CATPP_SKIP_INTEGRATION%"=="1" (
    echo Note: Windows 11 blocks silent native taskbar pinning; if using the default
    echo       Windows taskbar, right-click CatPP in the Start Menu -^> Pin to taskbar.
)
set "EC=0"
goto :done

:done_err
set "EC=1"
:done
if not "%CATPP_NO_PAUSE%"=="1" (
    echo.
    pause
)
exit /b %EC%

rem ---------------------------------------------------------------------------
:is_catpp_running
if not defined PS_EXE exit /b 0
%PS_EXE% -NoProfile -Command "$e=$env:EXE; if(Get-Process -Name CatPP -ErrorAction SilentlyContinue | Where-Object { try { $_.Path -and [string]::Equals($_.Path,$e,'OrdinalIgnoreCase') } catch { $false } }){ exit 1 }" >nul 2>&1
exit /b %errorlevel%

:copy_one
set "FULL=%~1"
set "DIR=%~dp1"
if "%DIR:~-1%"=="\" set "DIR=%DIR:~0,-1%"
if /i "%DIR%"=="%CATPP_SRC%" if /i "%~nx1"=="%SELF_NAME%" exit /b 0
setlocal EnableDelayedExpansion
set "REL=!FULL:%CATPP_SRC%\=!"
set "OUT=%DST%\!REL!"
for %%D in ("!OUT!") do if not exist "%%~dpD" mkdir "%%~dpD" >nul 2>&1
if exist "!OUT!" (
    fc /b "!FULL!" "!OUT!" >nul 2>&1
    if not errorlevel 1 (
        echo   [skip]    !REL! ^(unchanged^)
        endlocal
        exit /b 0
    )
    echo   [update]  !REL!
) else (
    echo   [install] !REL!
)
copy /y "!FULL!" "!OUT!" >nul
endlocal
exit /b 0

:update_integration
%PS_EXE% -NoProfile -Command "$ErrorActionPreference='SilentlyContinue'; $exe=$env:EXE; $ws=New-Object -ComObject WScript.Shell; function Set-Lnk($p,$l){ $d=Split-Path -Parent $p; if(!(Test-Path $d)){New-Item -ItemType Directory -Force -Path $d|Out-Null}; if(Test-Path $p){ try{ if([string]::Equals($ws.CreateShortcut($p).TargetPath,$exe,'OrdinalIgnoreCase')){ Write-Host ('  [skip]    '+$l+' shortcut (up to date)'); return } }catch{} }; $s=$ws.CreateShortcut($p); $s.TargetPath=$exe; $s.WorkingDirectory=(Split-Path -Parent $exe); $s.IconLocation=$exe+',0'; $s.Description='CatPP C++ Editor'; $s.Save(); Write-Host ('  [pin]     '+$l+' shortcut -> '+$p) }; Set-Lnk (Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs\CatPP.lnk') 'Start Menu'; Set-Lnk (Join-Path $env:APPDATA 'Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar\CatPP.lnk') 'Taskbar / Dock'; $df=Join-Path $env:APPDATA 'rustyfiles\dock-pins.json'; if(!(Test-Path $df)){ foreach($r in @($env:APPDATA,$env:LOCALAPPDATA)){ if(!$r -or !(Test-Path $r)){continue}; $h=Get-ChildItem $r -Directory | ForEach-Object{ Join-Path $_.FullName 'dock-pins.json' } | Where-Object{ Test-Path $_ } | Select-Object -First 1; if($h){$df=$h; break} } }; if(!(Test-Path $df)){ Write-Host '  [info]    RustyFiles dock-pins.json not found (taskbar pin covers mirror docks)' } else { $raw=[IO.File]::ReadAllText($df); $j=$raw|ConvertFrom-Json; if($j.seeded -ne $true){ Write-Host '  [info]    RustyFiles dock mirrors taskbar pins (shortcut updated above)' } else { $lo=$exe.ToLowerInvariant(); $ch=$false; $fd=$false; foreach($ln in @('pins','left')){ if(!$j.$ln){continue}; foreach($it in $j.$ln){ if($it.name -eq 'CatPP' -or ($it.launch -and $it.launch.path -and $it.launch.path.EndsWith('\CatPP.exe','OrdinalIgnoreCase'))){ $fd=$true; if(![string]::Equals($it.launch.path,$exe,'OrdinalIgnoreCase') -or $it.exe -ne $lo){ $it.exe=$lo; $it.launch.path=$exe; $it.icon.file=$exe; $ch=$true } } } }; if(!$fd){ $en=[pscustomobject]@{name='CatPP';aumid=$null;exe=$lo;launch=[pscustomobject]@{kind='exe';path=$exe;args=''};icon=[pscustomobject]@{kind='resource';file=$exe;index=0}}; if($null -eq $j.pins){$j|Add-Member -NotePropertyName pins -NotePropertyValue @($en)}else{$j.pins=@($j.pins)+$en}; $ch=$true }; if($ch){ [IO.File]::WriteAllText($df+'.catpp-bak',$raw,[Text.UTF8Encoding]::new($false)); [IO.File]::WriteAllText($df,($j|ConvertTo-Json -Depth 10),[Text.UTF8Encoding]::new($false)); Write-Host ('  [pin]     RustyFiles dock updated ('+$df+')') } else { Write-Host ('  [skip]    RustyFiles dock (already pinned to '+$exe+')') } } }"
exit /b 0

rem ---------------------------------------------------------------------------
:ensure_toolchains
set "CHECK_ONLY=%~1"
set "PACMAN_SYNCED=0"
echo.
echo Checking toolchain ^(MinGW-w64 ^& CMake^)...

call :find_mingw
set "MG_STATUS=%TOOL_STATUS%"
set "MG_BIN=%TOOL_BIN%"
set "MG_REASON=%TOOL_REASON%"

call :find_cmake
set "CM_STATUS=%TOOL_STATUS%"
set "CM_BIN=%TOOL_BIN%"
set "CM_REASON=%TOOL_REASON%"

if "%MG_STATUS%"=="ok" (
    echo   [skip]    MinGW-w64 healthy ^(%MG_BIN%^)
) else (
    if defined MG_BIN (echo   [%MG_STATUS%] MinGW-w64 at %MG_BIN%: %MG_REASON%) else (echo   [%MG_STATUS%] MinGW-w64: %MG_REASON%)
)
if "%CM_STATUS%"=="ok" (
    echo   [skip]    CMake healthy ^(%CM_BIN%^)
) else (
    if defined CM_BIN (echo   [%CM_STATUS%] CMake at %CM_BIN%: %CM_REASON%) else (echo   [%CM_STATUS%] CMake: %CM_REASON%)
)

if "%CHECK_ONLY%"=="1" (
    if "%MG_STATUS%"=="ok" if "%CM_STATUS%"=="ok" exit /b 0
    exit /b 3
)

set "MG_FIXED=0"
if not "%MG_STATUS%"=="ok" (
    set "MG_FIXED=1"
    set "MG_PKG=mingw-w64-x86_64-gcc"
    echo %MG_BIN% | findstr /i "\\ucrt64\\bin" >nul 2>&1 && set "MG_PKG=mingw-w64-ucrt-x86_64-gcc"
    set "MG_REPAIR=0"
    if "%MG_STATUS%"=="corrupt" set "MG_REPAIR=1"
    call :pacman_install "%MG_PKG%" %MG_REPAIR%
    call :find_mingw
    set "MG_STATUS=%TOOL_STATUS%"
    set "MG_BIN=%TOOL_BIN%"
    set "MG_REASON=%TOOL_REASON%"
)

set "CM_FIXED=0"
if not "%CM_STATUS%"=="ok" (
    set "CM_FIXED=1"
    set "CM_IN_PF=0"
    echo %CM_BIN% | findstr /i /b "%ProgramFiles%" >nul 2>&1 && set "CM_IN_PF=1"
    if "%CM_IN_PF%"=="1" (
        where winget >nul 2>&1
        if not errorlevel 1 (
            echo   [winget]  Repairing Kitware.CMake...
            winget install --id Kitware.CMake -e --force --source winget --accept-package-agreements --accept-source-agreements
        ) else (
            set "CM_PKG=mingw-w64-x86_64-cmake"
            set "CM_REPAIR=0"
            if "%CM_STATUS%"=="corrupt" set "CM_REPAIR=1"
            call :pacman_install "%CM_PKG%" %CM_REPAIR%
        )
    ) else (
        set "CM_PKG=mingw-w64-x86_64-cmake"
        echo %CM_BIN% | findstr /i "\\ucrt64\\bin" >nul 2>&1 && set "CM_PKG=mingw-w64-ucrt-x86_64-cmake"
        set "CM_REPAIR=0"
        if "%CM_STATUS%"=="corrupt" set "CM_REPAIR=1"
        call :pacman_install "%CM_PKG%" %CM_REPAIR%
    )
    call :find_cmake
    set "CM_STATUS=%TOOL_STATUS%"
    set "CM_BIN=%TOOL_BIN%"
    set "CM_REASON=%TOOL_REASON%"
)

if "%MG_STATUS%"=="ok" (
    call :ensure_path "%MG_BIN%" %MG_FIXED%
) else (
    echo   [error]   MinGW-w64 verification failed: %MG_REASON%
)
if "%CM_STATUS%"=="ok" (
    call :ensure_path "%CM_BIN%" %CM_FIXED%
) else (
    echo   [error]   CMake verification failed: %CM_REASON%
)

if "%MG_STATUS%"=="ok" if "%CM_STATUS%"=="ok" exit /b 0
exit /b 4

:find_mingw
set "TOOL_STATUS=missing"
set "TOOL_BIN="
set "TOOL_REASON=not installed"
if defined CATPP_MINGW_OVERRIDE goto :find_mingw_ov
for %%D in ("C:\msys64\mingw64\bin" "C:\msys64\ucrt64\bin" "C:\mingw64\bin" "C:\MinGW\bin") do call :try_mingw_if_exists "%%~D"
if "%TOOL_STATUS%"=="ok" exit /b 0
for /f "delims=" %%G in ('where g++.exe 2^>nul') do call :try_mingw "%%~dpG"
if "%TOOL_STATUS%"=="ok" exit /b 0
exit /b 1

:find_mingw_ov
call :check_mingw "%CATPP_MINGW_OVERRIDE%"
if not errorlevel 1 goto :find_mingw_ov_ok
set "TOOL_STATUS=missing"
if exist "%CATPP_MINGW_OVERRIDE%" set "TOOL_STATUS=corrupt"
set "TOOL_BIN=%CATPP_MINGW_OVERRIDE%"
set "TOOL_REASON=%CHK_REASON%"
exit /b 1

:find_mingw_ov_ok
set "TOOL_STATUS=ok"
set "TOOL_BIN=%CATPP_MINGW_OVERRIDE%"
set "TOOL_REASON=ok"
exit /b 0

:try_mingw_if_exists
if "%TOOL_STATUS%"=="ok" exit /b 0
if exist "%~1\g++.exe" call :try_mingw "%~1"
exit /b 0

:try_mingw
if "%TOOL_STATUS%"=="ok" exit /b 0
set "TD=%~1"
if "%TD:~-1%"=="\" set "TD=%TD:~0,-1%"
call :check_mingw "%TD%"
if not errorlevel 1 goto :try_mingw_ok
if "%TOOL_STATUS%"=="missing" goto :try_mingw_corrupt
exit /b 0

:try_mingw_ok
set "TOOL_STATUS=ok"
set "TOOL_BIN=%TD%"
set "TOOL_REASON=ok"
exit /b 0

:try_mingw_corrupt
set "TOOL_STATUS=corrupt"
set "TOOL_BIN=%TD%"
set "TOOL_REASON=%CHK_REASON%"
exit /b 0

:check_mingw
set "BD=%~1"
if "%BD:~-1%"=="\" set "BD=%BD:~0,-1%"
if not exist "%BD%" (set "CHK_REASON=directory missing" & exit /b 1)
if not exist "%BD%\g++.exe" (set "CHK_REASON=missing g++.exe" & exit /b 1)
if not exist "%BD%\gcc.exe" (set "CHK_REASON=missing gcc.exe" & exit /b 1)
if not exist "%BD%\ld.exe" (set "CHK_REASON=missing ld.exe" & exit /b 1)
if not exist "%BD%\windres.exe" (set "CHK_REASON=missing windres.exe" & exit /b 1)
for %%P in ("%BD%") do set "TROOT=%%~dpP"
if "%TROOT:~-1%"=="\" set "TROOT=%TROOT:~0,-1%"
set "CC1="
for /f "delims=" %%C in ('dir /b /s "%TROOT%\lib\gcc\cc1plus.exe" 2^>nul') do if not defined CC1 set "CC1=%%C"
if not defined CC1 (set "CHK_REASON=missing cc1plus.exe" & exit /b 1)
setlocal
set "PATH=%BD%;%PATH%"
"%BD%\g++.exe" --version >nul 2>&1
if errorlevel 1 (endlocal & set "CHK_REASON=g++.exe failed to run" & exit /b 1)
"%BD%\gcc.exe" --version >nul 2>&1
if errorlevel 1 (endlocal & set "CHK_REASON=gcc.exe failed to run" & exit /b 1)
"%BD%\ld.exe" --version >nul 2>&1
if errorlevel 1 (endlocal & set "CHK_REASON=ld.exe failed to run" & exit /b 1)
"%BD%\windres.exe" --version >nul 2>&1
if errorlevel 1 (endlocal & set "CHK_REASON=windres.exe failed to run" & exit /b 1)
set "TMPCPP=%TEMP%\catpp_hc_%RANDOM%.cpp"
> "%TMPCPP%" echo #include ^<iostream^>
"%BD%\g++.exe" -std=c++17 -fsyntax-only "%TMPCPP%" >nul 2>&1
set "SYNEC=%errorlevel%"
del /q "%TMPCPP%" >nul 2>&1
if not "%SYNEC%"=="0" (endlocal & set "CHK_REASON=C++ stdlib syntax check failed" & exit /b 1)
endlocal
set "CHK_REASON=ok"
exit /b 0

:find_cmake
set "TOOL_STATUS=missing"
set "TOOL_BIN="
set "TOOL_REASON=not installed"
if defined CATPP_CMAKE_OVERRIDE goto :find_cmake_ov
for %%D in ("C:\msys64\mingw64\bin" "C:\msys64\ucrt64\bin" "%ProgramFiles%\CMake\bin" "C:\mingw64\bin") do call :try_cmake_if_exists "%%~D"
if "%TOOL_STATUS%"=="ok" exit /b 0
for /f "delims=" %%C in ('where cmake.exe 2^>nul') do call :try_cmake "%%~dpC"
if "%TOOL_STATUS%"=="ok" exit /b 0
exit /b 1

:find_cmake_ov
call :check_cmake "%CATPP_CMAKE_OVERRIDE%"
if not errorlevel 1 goto :find_cmake_ov_ok
set "TOOL_STATUS=missing"
if exist "%CATPP_CMAKE_OVERRIDE%" set "TOOL_STATUS=corrupt"
set "TOOL_BIN=%CATPP_CMAKE_OVERRIDE%"
set "TOOL_REASON=%CHK_REASON%"
exit /b 1

:find_cmake_ov_ok
set "TOOL_STATUS=ok"
set "TOOL_BIN=%CATPP_CMAKE_OVERRIDE%"
set "TOOL_REASON=ok"
exit /b 0

:try_cmake_if_exists
if "%TOOL_STATUS%"=="ok" exit /b 0
if exist "%~1\cmake.exe" call :try_cmake "%~1"
exit /b 0

:try_cmake
if "%TOOL_STATUS%"=="ok" exit /b 0
set "TD=%~1"
if "%TD:~-1%"=="\" set "TD=%TD:~0,-1%"
call :check_cmake "%TD%"
if not errorlevel 1 goto :try_cmake_ok
if "%TOOL_STATUS%"=="missing" goto :try_cmake_corrupt
exit /b 0

:try_cmake_ok
set "TOOL_STATUS=ok"
set "TOOL_BIN=%TD%"
set "TOOL_REASON=ok"
exit /b 0

:try_cmake_corrupt
set "TOOL_STATUS=corrupt"
set "TOOL_BIN=%TD%"
set "TOOL_REASON=%CHK_REASON%"
exit /b 0

:check_cmake
set "BD=%~1"
if "%BD:~-1%"=="\" set "BD=%BD:~0,-1%"
if not exist "%BD%" (set "CHK_REASON=directory missing" & exit /b 1)
if not exist "%BD%\cmake.exe" (set "CHK_REASON=missing cmake.exe" & exit /b 1)
for %%P in ("%BD%") do set "TROOT=%%~dpP"
if "%TROOT:~-1%"=="\" set "TROOT=%TROOT:~0,-1%"
set "MODOK=0"
if exist "%TROOT%\share\cmake\Modules\CMakeGenericSystem.cmake" set "MODOK=1"
if "%MODOK%"=="0" (
    for /d %%M in ("%TROOT%\share\cmake-*") do if exist "%%~fM\Modules\CMakeGenericSystem.cmake" set "MODOK=1"
)
if "%MODOK%"=="0" (set "CHK_REASON=missing CMake Modules data" & exit /b 1)
setlocal
set "PATH=%BD%;%PATH%"
set "TMPCM=%TEMP%\catpp_cm_%RANDOM%.txt"
"%BD%\cmake.exe" --version > "%TMPCM%" 2>nul
if errorlevel 1 (del /q "%TMPCM%" >nul 2>&1 & endlocal & set "CHK_REASON=cmake --version failed" & exit /b 1)
findstr /i "cmake version" "%TMPCM%" >nul 2>&1
set "CMOK=%errorlevel%"
del /q "%TMPCM%" >nul 2>&1
if not "%CMOK%"=="0" (endlocal & set "CHK_REASON=cmake --version failed" & exit /b 1)
endlocal
set "CHK_REASON=ok"
exit /b 0

:pacman_install
set "PAC_PKG=%~1"
set "PAC_REP=%~2"
set "PAC=C:\msys64\usr\bin\pacman.exe"
if not exist "%PAC%" (
    where winget >nul 2>&1
    if errorlevel 1 (
        echo   [error]   winget not found; install MSYS2 manually from https://www.msys2.org/
        exit /b 1
    )
    echo   [install] Installing MSYS2 via winget...
    winget install --id MSYS2.MSYS2 -e --source winget --accept-package-agreements --accept-source-agreements
    if not exist "%PAC%" (
        echo   [error]   MSYS2 install did not create %PAC%
        exit /b 1
    )
)
if "%PACMAN_SYNCED%"=="0" (
    echo   [sync]    Refreshing MSYS2 package database...
    "%PAC%" -Sy --noconfirm
    set "PACMAN_SYNCED=1"
)
if "%PAC_REP%"=="1" (
    echo   [pacman]  Repairing %PAC_PKG%...
    "%PAC%" -S --noconfirm --overwrite "*" "%PAC_PKG%"
) else (
    echo   [pacman]  Installing %PAC_PKG%...
    "%PAC%" -S --needed --noconfirm "%PAC_PKG%"
)
exit /b %errorlevel%

:ensure_path
if not defined PS_EXE exit /b 0
set "ADD_DIR=%~1"
set "DO_PRE=%~2"
%PS_EXE% -NoProfile -Command "$d=$env:ADD_DIR.TrimEnd('\'); $pre=($env:DO_PRE -eq '1' -and $d -like 'C:\msys64\*'); $sc='Machine'; try { $c=[Environment]::GetEnvironmentVariable('Path',$sc) } catch { $sc='User'; $c=[Environment]::GetEnvironmentVariable('Path',$sc) }; $p=@($c -split ';' | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne '' }); $has=[bool]($p | Where-Object { [string]::Equals($_.TrimEnd('\'),$d,'OrdinalIgnoreCase') }); if($has -and (!$pre -or [string]::Equals($p[0].TrimEnd('\'),$d,'OrdinalIgnoreCase'))){ exit 0 }; if($has){ $p=@($p | Where-Object { ![string]::Equals($_.TrimEnd('\'),$d,'OrdinalIgnoreCase') }) }; $np=if($pre){ @($d)+$p }else{ $p+@($d) }; try { [Environment]::SetEnvironmentVariable('Path',($np -join ';'),$sc); Write-Host ('  [path]    Added '+$d+' to '+$sc+' PATH') } catch { Write-Host ('  [warn]    Could not update '+$sc+' PATH') }"
exit /b 0
