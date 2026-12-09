# ==============================================================================
#  VIGIL - COVERAGE REPORT
# ==============================================================================
#  Generates the Windows coverage target through the CMake preset.
#
#  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
#  See LICENSE file in the project root for full license text.
# ==============================================================================

[CmdletBinding()]
param(
    [switch]$NoOpen,
    [string]$ProjectRoot = ""
)

. "$PSScriptRoot\build-test-common.ps1"

if ([System.Environment]::OSVersion.Platform -ne [System.PlatformID]::Win32NT) {
    throw "The coverage runner must be executed on Windows."
}

if ([string]::IsNullOrWhiteSpace($ProjectRoot)) {
    $ProjectRoot = Find-ProjectRoot
}
else {
    $ProjectRoot = (Resolve-Path -LiteralPath $ProjectRoot).Path
}

foreach ($tool in @("cmake.exe", "clang++.exe", "llvm-profdata.exe", "llvm-cov.exe")) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        throw "Required tool '$tool' was not found in PATH."
    }
}

Set-Location -LiteralPath $ProjectRoot

Write-Host "`n[1/2] Configuring windows-ninja-coverage..." -ForegroundColor Cyan
& cmake.exe --preset windows-ninja-coverage --fresh
if ($LASTEXITCODE -ne 0) {
    throw "Coverage configuration failed with exit code $LASTEXITCODE."
}

Write-Host "`n[2/2] Building coverage target..." -ForegroundColor Cyan
& cmake.exe --build --preset windows-ninja-coverage --parallel
if ($LASTEXITCODE -ne 0) {
    throw "Coverage target failed with exit code $LASTEXITCODE."
}

$reportPath = Join-Path $ProjectRoot "build\windows-ninja-coverage\coverage-report\index.html"
if (-not (Test-Path -LiteralPath $reportPath)) {
    throw "Coverage completed without generating '$reportPath'."
}

Write-Host "`nCoverage report generated at: $reportPath" -ForegroundColor Green
if (-not $NoOpen) {
    Start-Process $reportPath
}
