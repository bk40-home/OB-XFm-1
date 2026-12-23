# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
<#
.SYNOPSIS
  OB-X FM-1: test, build and flash, as M-Vsynth2's and M-vance's flash.ps1.
.DESCRIPTION
  .\flash.ps1                test (only if something changed), build in WSL, install over USB-MIDI
  .\flash.ps1 -NoInstall     test and build only
  .\flash.ps1 -SkipTests     straight to the build
  .\flash.ps1 -InstallOnly   install the package already built
  .\flash.ps1 -Port "FM-1"   a MIDI port by (part of) its name
  .\flash.ps1 -Serve         only the web pages: the panel and the library on http://localhost:8002 (Ctrl+C stops)
  .\flash.ps1 -Sim           the panel's simulator built again from app/ (WSL, Emscripten), then -Serve
  Once, on Windows:  py -m pip install mido python-rtmidi
#>
param([switch]$SkipTests, [switch]$NoInstall, [switch]$InstallOnly, [switch]$Serve, [switch]$Sim, [string]$Port = "", [switch]$NoPause)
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

if ($Sim) {
    $rc = Invoke-Wsl "simulator" "sh tools/build_sim.sh"
    if ($rc -ne 0) { Finish $rc "The simulator did not build (exit $rc): docs\panel\sim is as it was." }
    $Serve = $true
}
if ($Serve) {
    $py = Get-Command py.exe -ErrorAction SilentlyContinue
    if (-not $py) { $py = Get-Command python.exe -ErrorAction SilentlyContinue }
    if (-not $py) { Finish 1 "No Windows Python found." }
    & $py.Source (Join-Path $root "tools\serve.py") --open
    exit $LASTEXITCODE
}

if (-not $InstallOnly) {
    if (-not (Get-Command wsl.exe -ErrorAction SilentlyContinue)) { Finish 1 "wsl.exe not found: install WSL first." }
    if (-not $SkipTests) {
        $rc = Invoke-Wsl "tests" "sh tests/run_tests.sh"
        if ($rc -ne 0) { Finish $rc "Tests FAILED (exit $rc): nothing built or installed." }
    }
    $before = if (Test-Path $pkg) { (Get-Item $pkg).LastWriteTime } else { [datetime]::MinValue }
    $rc = Invoke-Wsl "build" "sh build.sh"
    if ($rc -ne 0) { Finish $rc "Build FAILED (exit $rc): nothing installed." }
    if (-not (Test-Path $pkg) -or (Get-Item $pkg).LastWriteTime -le $before) {
        Finish 1 "The build reported success but $pkg was not rewritten: not installing an old package."
    }
}
if (-not (Test-Path $pkg)) { Finish 1 "No package at $pkg." }
Write-Host ("Package: {0} ({1:N0} bytes)" -f $pkg, (Get-Item $pkg).Length)
if ($NoInstall) { Finish 0 "Built. Not installed (-NoInstall)." }

$py = Get-Command py.exe -ErrorAction SilentlyContinue
if ($py) { $pyArgs = @("-3") } else { $py = Get-Command python.exe -ErrorAction SilentlyContinue; $pyArgs = @() }
if (-not $py) { Finish 1 "No Windows Python found. Install it, then: py -m pip install mido python-rtmidi" }
$inst = @((Join-Path $root "base\tools\fm1_install.py"), $pkg, "--yes")
if ($Port) { $inst += @("--port", $Port) }
Write-Host "`n== install" -ForegroundColor Cyan
& $py.Source @pyArgs @inst
$rc = $LASTEXITCODE
$hint = @{
    0 = "Installed: OB-X FM-1 is running."
    1 = "Install cancelled or failed."
    2 = "Bad package, or mido / python-rtmidi missing: py -m pip install mido python-rtmidi"
    3 = "FM-1 not found. Plugged in and on? Close anything holding its MIDI port (a library page, a DAW)."
    4 = "Connection lost during the install. Run .\flash.ps1 -InstallOnly: it finishes an interrupted one."
    5 = "Timeout. Run .\flash.ps1 -InstallOnly; if the FM-1 stays black, hold OCT- at power-on (USB rescue)."
    6 = "Wrong model, or another identity after the install."
}
$msg = $hint[$rc]; if (-not $msg) { $msg = "Install ended with exit $rc." }
Finish $rc $msg
