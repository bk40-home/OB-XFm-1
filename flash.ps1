# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
<#
.SYNOPSIS
  OB-X FM-1: test, build and flash the FM-1, build the web panel's simulator, rebuild the factory banks, or serve the
  pages - from one script (Windows). Run with no arguments for an interactive menu (as JT-80x0's); pass switches to skip it.

.DESCRIPTION
  Run  .\flash.ps1  with no arguments and pick from a menu. Or drive it directly:
    -Build firmware (default)  WSL tests (only when something changed since they last passed: tests/run_tests.sh),
                               WSL `sh build.sh` -> app\build\obxfm1.fwsc, install over USB-MIDI.
    -Build sim                 WSL `sh tools/build_sim.sh` -> docs\panel\sim (WebAssembly). Fetches Zig once.
    -Build all                 the firmware flow, then the simulator.
    -Serve                     after the builds (or on its own), serve docs\ on http://localhost:8002 (panel, library).
    -Sim                       as before: the simulator, then serve (= -Build sim -Serve).
    -Factory                   rebuild the factory banks from OB-Xf's patches first (tools/patch/gen_patches.py, then
                               tools/patch/check.sh); needs OB-Xf beside this repo (..\OB-Xf).
    -SkipTests / -NoInstall    as before.
    -ForceTests                run every test even when nothing changed since they last passed (menu T).
    -Jieli                     the same firmware with JieLi's compiler, to compare (default: the open one, fetched once).
    -InstallOnly               install the package already built (finishes an interrupted install; menu I).
    -Port "FM-1"               a MIDI port by (part of) its name.

  WSL builds this folder in place (/mnt/c/...) through a login shell, so JIELI_TOOLCHAIN / AC79_SDK set in your WSL
  profile are used.
  Once, on Windows:  py -m pip install mido python-rtmidi

.EXAMPLE
  .\flash.ps1                       menu
  .\flash.ps1 -SkipTests            build + flash, no tests
  .\flash.ps1 -Build sim -Serve     build the simulator and serve it
  .\flash.ps1 -Build all -Serve     firmware (tests+build+flash), then simulator, then serve
  .\flash.ps1 -Factory              rebuild the factory banks from OB-Xf, then test, build, flash
  .\flash.ps1 -InstallOnly          install app\build\obxfm1.fwsc again
#>
param(
    [ValidateSet('firmware','sim','all')]
    [string]$Build = 'firmware',
    [switch]$SkipTests,
    [switch]$ForceTests,
    [switch]$NoInstall,
    [switch]$InstallOnly,
    [switch]$Jieli,
    [switch]$Factory,
    [switch]$Serve,
    [switch]$Sim,
    [string]$Port = "",
    [switch]$NoPause
)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$pkg = Join-Path $root "app\build\obxfm1.fwsc"

function Finish([int]$code, [string]$msg) {
    if ($code -eq 0) { Write-Host "`n$msg" -ForegroundColor Green } else { Write-Host "`n$msg" -ForegroundColor Red }
    if (-not $NoPause) { Read-Host "Press Enter to close" | Out-Null }
    exit $code
}

function Invoke-Wsl([string]$what, [string]$cmd) {
    Write-Host "`n== $what (WSL: $cmd)" -ForegroundColor Cyan
    & wsl.exe --cd "$root" -e bash -lc "$cmd" | Out-Host
    return $LASTEXITCODE
}

# Windows Python into $script:py / $script:pyArgs (py.exe -3 when there is one)
function Find-WinPython {
    $script:py = Get-Command py.exe -ErrorAction SilentlyContinue; $script:pyArgs = @("-3")
    if (-not $script:py) { $script:py = Get-Command python.exe -ErrorAction SilentlyContinue; $script:pyArgs = @() }
    if (-not $script:py) { Finish 1 "No Windows Python found. Install it, then: py -m pip install mido python-rtmidi" }
}

# what to run, as plain flags (set from the menu, or from the switches above)
$doFactory = $false; $doTests = $false; $doFirmware = $false; $doInstall = $false; $doSim = $false; $doServe = $false

if ($PSBoundParameters.Count -eq 0) {
    # ---- interactive menu (no arguments were given): JT-80x0's numbering; its 8, 9 and S (dock trial, fm1-dock
    # module, SMK-37) have no OB-X FM-1 build, so they are not offered
    Write-Host ""
    Write-Host "  OB-X FM-1" -ForegroundColor Yellow
    Write-Host "  1  Firmware: test (if changed), build, flash the FM-1   (default)"
    Write-Host "  T  Firmware: ALL tests (even unchanged), build, flash the FM-1"
    Write-Host "  F  Firmware: build, flash the FM-1, no tests (quick)"
    Write-Host "  2  Firmware: test and build only (no flash)"
    Write-Host "  3  Simulator: build (docs\panel\sim)"
    Write-Host "  4  Simulator: build and serve"
    Write-Host "  5  Everything: firmware flash + simulator + serve"
    Write-Host "  6  Rebuild factory banks from OB-Xf (..\OB-Xf), then firmware flash"
    Write-Host "  7  Serve docs only (no build): panel and library on http://localhost:8002"
    Write-Host "  I  Install the package already built (finishes an interrupted install)"
    Write-Host "  Q  Quit"
    $choice = Read-Host "Choose [1]"
    if ([string]::IsNullOrWhiteSpace($choice)) { $choice = "1" }
    switch ($choice.ToUpper()) {
        "1" { $doTests = $true; $doFirmware = $true; $doInstall = $true }
        "T" { $ForceTests = $true; $doTests = $true; $doFirmware = $true; $doInstall = $true }
        "F" { $doFirmware = $true; $doInstall = $true }
        "2" { $doTests = $true; $doFirmware = $true }
        "3" { $doSim = $true }
        "4" { $doSim = $true; $doServe = $true }
        "5" { $doTests = $true; $doFirmware = $true; $doInstall = $true; $doSim = $true; $doServe = $true }
        "6" { $doFactory = $true; $doTests = $true; $doFirmware = $true; $doInstall = $true }
        "7" { $doServe = $true }
        "I" { $doInstall = $true }
        "Q" { Finish 0 "Nothing to do." }
        default { Finish 1 "Unknown choice '$choice'." }
    }
} else {
    # ---- driven by switches (the old ones behave as before)
    if ($Sim) { $Build = 'sim'; $Serve = $true }
    if ($InstallOnly) {
        $doInstall = $true
    } elseif ($Serve -and -not $PSBoundParameters.ContainsKey('Build') -and -not $Sim -and -not $Factory) {
        $doServe = $true                                   # -Serve alone: only the pages, as before
    } else {
        $doFirmware = $Build -in @('firmware','all')
        $doSim      = $Build -in @('sim','all')
        $doFactory  = [bool]$Factory
        $doTests    = $doFirmware -and -not $SkipTests
        $doInstall  = $doFirmware -and -not $NoInstall
        $doServe    = [bool]$Serve
    }
}

if (($doFactory -or $doTests -or $doFirmware -or $doSim) -and -not (Get-Command wsl.exe -ErrorAction SilentlyContinue)) {
    Finish 1 "wsl.exe not found: install WSL first."
}

# ---- 0. rebuild the factory banks first (optional): OB-Xf's patches -> app/patch/gen, then checked against OB-Xf's files
if ($doFactory) {
    $rc = Invoke-Wsl "factory banks" "[ -d ../OB-Xf ] || { echo 'no OB-Xf beside this repo (../OB-Xf)'; exit 1; }; python3 tools/patch/gen_patches.py && sh tools/patch/check.sh"
    if ($rc -ne 0) { Finish $rc "Factory bank rebuild FAILED (exit $rc): nothing else built." }
}

# ---- 1. tests (the host C compiler is needed for them; the device build is not)
if ($doTests) {
    $rc = Invoke-Wsl "tests" "sh tests/run_tests.sh$(if ($ForceTests) { ' --all' })"
    if ($rc -ne 0) { Finish $rc "Tests FAILED (exit $rc): nothing built or installed." }
}

# ---- 2. firmware build
if ($doFirmware) {
    $before = if (Test-Path $pkg) { (Get-Item $pkg).LastWriteTime } else { [datetime]::MinValue }
    $rc = Invoke-Wsl "build" $(if ($Jieli) { "FM1B_TOOLCHAIN=jieli sh build.sh" } else { "sh build.sh" })
    if ($rc -ne 0) { Finish $rc "Build FAILED (exit $rc): nothing installed." }
    if (-not (Test-Path $pkg) -or (Get-Item $pkg).LastWriteTime -le $before) {
        Finish 1 "The build reported success but $pkg was not rewritten: not installing an old package."
    }
    Write-Host ("Package: {0} ({1:N0} bytes, {2})" -f $pkg, (Get-Item $pkg).Length, (Get-Item $pkg).LastWriteTime)
    if (-not $doInstall) { Write-Host "`nFirmware built: $pkg (not installed)" -ForegroundColor Green }
}

# ---- 2b. install over USB-MIDI (Windows Python: WSL cannot see the FM-1's MIDI port)
if ($doInstall) {
    if (-not (Test-Path $pkg)) { Finish 1 "No package at $pkg." }
    Find-WinPython
    $inst = @((Join-Path $root "base\tools\fm1_install.py"), $pkg, "--yes")
    if ($Port) { $inst += @("--port", $Port) }
    Write-Host "`n== install (Windows: $($py.Name) base\tools\fm1_install.py)" -ForegroundColor Cyan
    & $py.Source @pyArgs @inst
    $rc = $LASTEXITCODE
    $hint = @{
        0   = "Installed: OB-X FM-1 is running."
        1   = "Install cancelled or failed."
        2   = "Bad package, or mido / python-rtmidi missing: py -m pip install mido python-rtmidi"
        3   = "FM-1 not found. Plugged in and on? Close anything holding its MIDI port (a library page, a DAW)."
        4   = "Connection lost during the install. Run again (menu I / -InstallOnly): it finishes an interrupted one."
        5   = "Timeout. Run again (menu I / -InstallOnly); if the FM-1 stays black, hold OCT- at power-on (USB rescue)."
        6   = "Wrong model, or another identity after the install."
        130 = "Interrupted. If the FM-1 is in update mode, run the install again (menu I) to finish it."
    }
    $msg = $hint[$rc]; if (-not $msg) { $msg = "Install ended with exit $rc." }
    if ($rc -ne 0) { Finish $rc $msg }            # flash failed: stop (don't go on to the simulator)
    Write-Host "`n$msg" -ForegroundColor Green
}

# ---- 3. simulator build (WebAssembly into docs\panel\sim)
if ($doSim) {
    $rc = Invoke-Wsl "simulator" "sh tools/build_sim.sh"
    if ($rc -ne 0) { Finish $rc "The simulator did not build (exit $rc): docs\panel\sim is as it was." }
    Write-Host "`nSimulator built -> docs\panel\sim" -ForegroundColor Green
}

# ---- 4. serve docs\ for the panel and the library (blocks until Ctrl+C)
if ($doServe) {
    Find-WinPython
    Write-Host "`n== serve  http://localhost:8002/   (panel: /panel/, library: /library.html)   Ctrl+C to stop" -ForegroundColor Cyan
    & $py.Source @pyArgs (Join-Path $root "tools\serve.py") --open
    Finish 0 "Server stopped."
}

Finish 0 "Done."
