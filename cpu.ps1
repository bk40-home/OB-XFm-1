# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
<#
.SYNOPSIS
  OB-X FM-1: its CPU figures over USB, no photos.
.DESCRIPTION
  .\cpu.ps1              the readings: Bluetooth off, on, and with the phone connected; prints and keeps a table (build\cpu)
  .\cpu.ps1 -Linked      what the web panel's link costs: not linked, linked, a knob turning (close the panel's page first)
  .\cpu.ps1 -Now         one line of what it is doing now
  .\cpu.ps1 -Listen      stays on, so that Claude can ask for readings through build\cpu\ask.txt; Ctrl+C ends it
  .\cpu.ps1 -Port "FM-1" a MIDI port by (part of) its name
  Once, on Windows:  py -m pip install mido python-rtmidi
#>
param([switch]$Now, [switch]$Linked, [switch]$Listen, [string]$Port = "", [int]$Secs = 10, [switch]$NoPause)
$py = Get-Command py.exe -ErrorAction SilentlyContinue
if ($py) { $pyArgs = @("-3") } else { $py = Get-Command python.exe -ErrorAction SilentlyContinue; $pyArgs = @() }
if (-not $py) { Write-Host "No Windows Python found. Install it, then: py -m pip install mido python-rtmidi" -ForegroundColor Red; exit 1 }
$run = @((Join-Path $PSScriptRoot "tools\cpu.py"), "--secs", "$Secs")
if ($Now) { $run += "--now" }
if ($Linked) { $run += "--linked" }
if ($Listen) { $run += "--listen" }
if ($Port) { $run += @("--port", $Port) }
& $py.Source @pyArgs @run
$rc = $LASTEXITCODE
if (-not $NoPause -and -not $Now) { Read-Host "Press Enter to close" | Out-Null }
exit $rc
