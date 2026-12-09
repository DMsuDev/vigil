# ==============================================================================
#  VIGIL - COMPLETE BUILD AND TEST MATRIX
# ==============================================================================
#  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
#  See LICENSE file in the project root for full license text.
# ==============================================================================

[CmdletBinding()]
param(
    [Alias("h", "?")][switch]$Help,
    [ValidateSet("Debug", "Release")][string]$Configuration = "Debug",
    [string]$ProjectRoot = ""
)

if ($Help) {
    @"
Vigil - complete Windows and WSL/Linux build/test matrix

Usage:
  .\run-build-test-matrix.ps1 [-Configuration Debug|Release]
                              [-ProjectRoot <path>]

Runs:
  - WSL/Linux ASan + UBSan
  - WSL/Linux TSan
  - Windows static
  - Windows shared
  - Windows Ninja ASan
"@ | Write-Host
    exit 0
}

. "$PSScriptRoot\build-test-common.ps1"

$profiles = @(
    "linux-asan",
    "linux-tsan",
    "windows-static",
    "windows-shared",
    "windows-ninja-asan"
)

if (-not (Invoke-BuildTestProfiles -Profiles $profiles `
    -Configuration $Configuration -ProjectRoot $ProjectRoot)) {
    exit 1
}
