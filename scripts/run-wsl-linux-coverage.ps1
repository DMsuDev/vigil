# ==============================================================================
#  VIGIL - WSL/LINUX COVERAGE RUNNER
# ==============================================================================
#  Generates the Linux coverage target through the CMake preset.
#
#  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
#  See LICENSE file in the project root for full license text.
# ==============================================================================

[CmdletBinding()]
param(
    [Alias("h", "?")][switch]$Help,
    [switch]$NoOpen,
    [string]$ProjectRoot = ""
)

if ($Help) {
    @"
Vigil - WSL/Linux coverage runner

Usage:
  .\run-wsl-linux-coverage.ps1 [-NoOpen] [-ProjectRoot <path>]

Uses the linux-coverage configure and build presets.
"@ | Write-Host
    exit 0
}

. "$PSScriptRoot\build-test-common.ps1"

if ([System.Environment]::OSVersion.Platform -ne [System.PlatformID]::Win32NT) {
    throw "The WSL/Linux coverage runner must be executed on Windows."
}

if (-not (Get-Command wsl.exe -ErrorAction SilentlyContinue)) {
    throw "wsl.exe is not available."
}

if ([string]::IsNullOrWhiteSpace($ProjectRoot)) {
    $ProjectRoot = Find-ProjectRoot
}
else {
    $ProjectRoot = (Resolve-Path -LiteralPath $ProjectRoot).Path
}

$wslRootLines = @(
    & wsl.exe wslpath -a $ProjectRoot.Replace("\", "/") 2>&1
)
if ($LASTEXITCODE -ne 0) {
    throw "Could not translate '$ProjectRoot' to a WSL path."
}
$wslRoot = ($wslRootLines | Select-Object -Last 1).ToString().Trim()

$prerequisites = @(
    'command -v cmake >/dev/null',
    'command -v gcc >/dev/null',
    'command -v g++ >/dev/null',
    'command -v gcov >/dev/null',
    'command -v lcov >/dev/null',
    'command -v genhtml >/dev/null'
) -join " && "
& wsl.exe --cd $wslRoot sh -lc $prerequisites
if ($LASTEXITCODE -ne 0) {
    throw "WSL requires cmake, gcc, g++, gcov, lcov, and genhtml in PATH."
}

Write-Host "`n[1/2] Configuring linux-coverage..." -ForegroundColor Cyan
& wsl.exe --cd $wslRoot env CC=gcc CXX=g++ cmake --preset linux-coverage --fresh
if ($LASTEXITCODE -ne 0) {
    throw "Coverage configuration failed with exit code $LASTEXITCODE."
}

Write-Host "`n[2/2] Building coverage target..." -ForegroundColor Cyan
& wsl.exe --cd $wslRoot cmake --build --preset linux-coverage --parallel 1
if ($LASTEXITCODE -ne 0) {
    throw "Coverage target failed with exit code $LASTEXITCODE."
}

$reportPath = Join-Path $ProjectRoot "build\linux-coverage\coverage-report\index.html"
if (-not (Test-Path -LiteralPath $reportPath)) {
    throw "Coverage completed without generating '$reportPath'."
}

Write-Host "`nCoverage report generated at: $reportPath" -ForegroundColor Green
if (-not $NoOpen) {
    Start-Process $reportPath
}
