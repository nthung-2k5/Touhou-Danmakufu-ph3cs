<#
.SYNOPSIS
  Times collision detection in the real engine under fixed loads (tests/stages/stress/CollisionStress.lua).
.DESCRIPTION
  Each scenario runs the stress stage as a replay test (as fast as the machine allows, vsync off) with --collision-stats and
  prints the median times. Use a Release build: a Debug build's numbers say nothing about the game.
.EXAMPLE
  cmake --preset mingw-release
  cmake --build --preset mingw-release --target DnhExecutor
  pwsh tools/collision_bench.ps1                       # -Game <build tree>/bin for another build
#>
param(
  [string]$Game = "",
  [string]$Exe = "th_dnh_ph3cs.exe",
  [int]$Frames = 660,
  [string]$OutDir = (Join-Path ([IO.Path]::GetTempPath()) "dnh-collision-bench")
)
$ErrorActionPreference = "Stop"

$root = Split-Path $PSScriptRoot -Parent
$game = if ($Game) { $Game } else { Join-Path $root "build/mingw-release/bin" }
$exePath = Join-Path $game $Exe
if (-not (Test-Path $exePath)) { throw "No executable at $exePath (see the example in this script's help)" }

$scripts = Join-Path $game "script/_collision_stress"
if (Test-Path $scripts) { throw "$scripts is already there; remove it first" }
New-Item -ItemType Directory -Force $OutDir | Out-Null

$scenarios = @(
  @{ name = "bullets-1000"; bullets = 1000; lasers = 0; erasers = 0 }
  @{ name = "bullets-3000"; bullets = 3000; lasers = 0; erasers = 0 }
  @{ name = "bullets-9800"; bullets = 9800; lasers = 0; erasers = 0 }
  @{ name = "curve-lasers-100x60"; bullets = 0; lasers = 100; erasers = 0 }
  @{ name = "erasers-32-vs-3000"; bullets = 3000; lasers = 0; erasers = 32 }
  @{ name = "erasers-256-vs-3000"; bullets = 3000; lasers = 0; erasers = 256 }
  @{ name = "erasers-256-vs-9000"; bullets = 9000; lasers = 0; erasers = 256 }
)

try {
  New-Item -ItemType Directory $scripts | Out-Null
  Copy-Item (Join-Path $root "tests/stages/stress/CollisionStress.lua") $scripts

  $results = foreach ($s in $scenarios) {
    "return {{ bullets = {0}, lasers = {1}, nodes = 60, erasers = {2} }}" -f $s.bullets, $s.lasers, $s.erasers |
      Set-Content (Join-Path $scripts "Config.lua")

    $stats = Join-Path $OutDir "$($s.name).json"
    Remove-Item $stats -ErrorAction Ignore
    $arguments = @(
      "--replay-test", (Join-Path $root "tests/replays/exrumia_synthetic.rpy"),
      "--script", "script/_collision_stress/CollisionStress.lua",
      "--report", (Join-Path $OutDir "$($s.name).report.json"),
      "--max-frames", $Frames,
      "--collision-stats", $stats
    )
    $process = Start-Process $exePath -ArgumentList $arguments -WorkingDirectory $game -PassThru -Wait
    if ($process.ExitCode -ne 0 -or -not (Test-Path $stats)) { throw "$($s.name): exit code $($process.ExitCode), no stats" }

    $j = Get-Content $stats -Raw | ConvertFrom-Json
    [pscustomobject]@{
      Scenario   = $s.name
      Shots      = [int]$j.shots.median
      Targets    = [int]$j.targets.median
      Candidates = [int]$j.candidates.median
      Hits       = [int]$j.hits.median
      RegisterUs = $j.registerUs.median
      PairUs     = $j.pairUs.median
      HitUs      = $j.hitUs.median
      ClearUs    = $j.clearUs.median
      StageUs    = $j.stageUs.median
      FrameUs    = $j.frameUs.median
    }
  }
  "What was on screen each frame (medians):"
  $results | Format-Table Scenario, Shots, Targets, Candidates, Hits -AutoSize | Out-String -Width 160
  "Microseconds per frame (medians); a frame at 60 per second has 16667:"
  $results | Format-Table Scenario, RegisterUs, PairUs, HitUs, ClearUs, StageUs, FrameUs -AutoSize | Out-String -Width 160
  "Full summaries (mean, median, p95, max) are in $OutDir"
}
finally {
  Remove-Item $scripts -Recurse -Force -ErrorAction Ignore
}
