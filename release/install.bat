@echo off
setlocal
set "CATPP_SRC=%~dp0"
set "CATPP_SELF=%~f0"
if "%CATPP_NO_ELEVATE%"=="1" goto :run
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Requesting administrator permission to install CatPP to Program Files...
    powershell -NoProfile -Command "Start-Process -FilePath $env:CATPP_SELF -Verb RunAs"
    exit /b
)
:run
powershell -NoProfile -ExecutionPolicy Bypass -Command "$t=[IO.File]::ReadAllText($env:CATPP_SELF); $i=$t.LastIndexOf('#__PS1__'); Invoke-Expression $t.Substring($i)"
set "EC=%errorlevel%"
if not "%CATPP_NO_PAUSE%"=="1" (
    echo.
    pause
)
exit /b %EC%

#__PS1__

$ErrorActionPreference = 'Stop'
$src = [IO.Path]::GetFullPath($env:CATPP_SRC).TrimEnd('\')
$dst = if ($env:CATPP_TARGET_DIR) { $env:CATPP_TARGET_DIR } else { Join-Path $env:ProgramFiles 'CatPP' }
$exe = Join-Path $dst 'CatPP.exe'

Write-Host "CatPP Portable Installer / Updater"
Write-Host "  Source : $src"
Write-Host "  Target : $dst"
Write-Host ""

if (-not (Test-Path (Join-Path $src 'CatPP.exe'))) {
    Write-Host "[error] CatPP.exe not found in $src" -ForegroundColor Red
    exit 1
}

# Wait if the installed copy is currently running (skip check when testing elsewhere without matching path)
while ($true) {
    $running = Get-Process -Name 'CatPP' -ErrorAction SilentlyContinue | Where-Object {
        try { $_.Path -and [string]::Equals($_.Path, $exe, 'OrdinalIgnoreCase') } catch { $false }
    }
    if (-not $running) { break }
    Write-Host "[wait] CatPP is currently running from $dst." -ForegroundColor Yellow
    if ($env:CATPP_NO_PAUSE -eq '1') { exit 2 }
    [void](Read-Host 'Close CatPP and press Enter to retry')
}

# 1. Create target dir and copy only new or changed files
New-Item -ItemType Directory -Force -Path $dst | Out-Null
$selfName = [IO.Path]::GetFileName($env:CATPP_SELF)
$files = Get-ChildItem -Path $src -File -Recurse | Where-Object {
    -not ($_.DirectoryName -eq $src -and $_.Name -ieq $selfName)
}
foreach ($f in $files) {
    $rel = $f.FullName.Substring($src.Length + 1)
    $out = Join-Path $dst $rel
    $outDir = Split-Path -Parent $out
    if (-not (Test-Path $outDir)) { New-Item -ItemType Directory -Force -Path $outDir | Out-Null }
    if (Test-Path $out) {
        $hSrc = (Get-FileHash -Algorithm SHA256 -Path $f.FullName).Hash
        $hDst = (Get-FileHash -Algorithm SHA256 -Path $out).Hash
        if ($hSrc -eq $hDst) {
            Write-Host "  [skip]    $rel (unchanged)"
            continue
        }
        Write-Host "  [update]  $rel"
    } else {
        Write-Host "  [install] $rel"
    }
    Copy-Item -LiteralPath $f.FullName -Destination $out -Force
}

if ($env:CATPP_SKIP_INTEGRATION -eq '1') {
    Write-Host "`nDone (files only)."
    exit 0
}

# 2. Helper to create/update .lnk only when missing or target differs
$ws = New-Object -ComObject WScript.Shell
function Set-Shortcut($lnkPath, $target, $label) {
    $dir = Split-Path -Parent $lnkPath
    if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }
    $curTarget = ''
    if (Test-Path $lnkPath) {
        try { $curTarget = $ws.CreateShortcut($lnkPath).TargetPath } catch {}
        if ([string]::Equals($curTarget, $target, 'OrdinalIgnoreCase')) {
            Write-Host "  [skip]    $label shortcut (up to date)"
            return
        }
    }
    $sc = $ws.CreateShortcut($lnkPath)
    $sc.TargetPath = $target
    $sc.WorkingDirectory = (Split-Path -Parent $target)
    $sc.IconLocation = "$target,0"
    $sc.Description = 'CatPP C++ Editor'
    $sc.Save()
    Write-Host "  [pin]     $label shortcut -> $lnkPath"
}

$startLnk = Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs\CatPP.lnk'
Set-Shortcut $startLnk $exe 'Start Menu'

# Feeds RustyFiles dock mirror (when unseeded) and other docks that watch Windows taskbar pins
$taskbarLnk = Join-Path $env:APPDATA 'Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar\CatPP.lnk'
Set-Shortcut $taskbarLnk $exe 'Taskbar / Dock'

# 3. RustyFiles own dock pins (dock-pins.json, when seeded=true)
function Find-DockPins {
    $primary = Join-Path $env:APPDATA 'rustyfiles\dock-pins.json'
    if (Test-Path $primary) { return $primary }
    foreach ($root in @($env:APPDATA, $env:LOCALAPPDATA)) {
        if (-not $root -or -not (Test-Path $root)) { continue }
        $hit = Get-ChildItem -Path $root -Directory -ErrorAction SilentlyContinue |
            ForEach-Object { Join-Path $_.FullName 'dock-pins.json' } |
            Where-Object { Test-Path $_ } | Select-Object -First 1
        if ($hit) { return $hit }
    }
    return $null
}

$dockFile = Find-DockPins
if (-not $dockFile) {
    Write-Host "  [info]    RustyFiles dock-pins.json not found (taskbar pin covers mirror docks)"
} else {
    try {
        $raw = [IO.File]::ReadAllText($dockFile)
        $json = $raw | ConvertFrom-Json
        if ($json.seeded -ne $true) {
            Write-Host "  [info]    RustyFiles dock mirrors taskbar pins (shortcut updated above)"
        } else {
            $exeLower = $exe.ToLowerInvariant()
            $changed = $false
            $found = $false
            foreach ($listName in @('pins', 'left')) {
                $arr = $json.$listName
                if (-not $arr) { continue }
                foreach ($item in $arr) {
                    $isCat = ($item.name -eq 'CatPP') -or
                             ($item.launch -and $item.launch.path -and $item.launch.path.EndsWith('\CatPP.exe', 'OrdinalIgnoreCase'))
                    if ($isCat) {
                        $found = $true
                        if (-not [string]::Equals($item.launch.path, $exe, 'OrdinalIgnoreCase') -or
                            $item.exe -ne $exeLower) {
                            $item.exe = $exeLower
                            $item.launch.path = $exe
                            $item.icon.file = $exe
                            $changed = $true
                        }
                    }
                }
            }
            if (-not $found) {
                $entry = [pscustomobject]@{
                    name   = 'CatPP'
                    aumid  = $null
                    exe    = $exeLower
                    launch = [pscustomobject]@{ kind = 'exe'; path = $exe; args = '' }
                    icon   = [pscustomobject]@{ kind = 'resource'; file = $exe; index = 0 }
                }
                if ($null -eq $json.pins) {
                    $json | Add-Member -NotePropertyName pins -NotePropertyValue @($entry)
                } else {
                    $json.pins = @($json.pins) + $entry
                }
                $changed = $true
            }
            if ($changed) {
                [IO.File]::WriteAllText("$dockFile.catpp-bak", $raw, [Text.UTF8Encoding]::new($false))
                $outJson = $json | ConvertTo-Json -Depth 10
                [IO.File]::WriteAllText($dockFile, $outJson, [Text.UTF8Encoding]::new($false))
                Write-Host "  [pin]     RustyFiles dock updated ($dockFile)"
            } else {
                Write-Host "  [skip]    RustyFiles dock (already pinned to $exe)"
            }
        }
    } catch {
        Write-Host "  [warn]    Could not update RustyFiles dock-pins.json: $($_.Exception.Message)" -ForegroundColor Yellow
    }
}

Write-Host ""
Write-Host "CatPP installed/updated at $dst" -ForegroundColor Green
Write-Host "Note: Windows 11 blocks silent native taskbar pinning; if using the default"
Write-Host "      Windows taskbar, right-click CatPP in the Start Menu -> Pin to taskbar."
