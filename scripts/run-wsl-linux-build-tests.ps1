# ==============================================================================
#  VIGIL - WSL/LINUX BUILD AND TEST RUNNER
# ==============================================================================
#  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
#  See LICENSE file in the project root for full license text.
# ==============================================================================

[CmdletBinding()]
param(
    [Alias("h", "?")][switch]$Help,
    [ValidateSet("All", "Asan", "Tsan")][string]$Target = "All",
    [ValidateSet("Debug", "Release")][string]$Configuration = "Debug",
    [string]$ProjectRoot = ""
)

if ($Help) {
    @"
Vigil - WSL/Linux build and test runner

Usage:
  .\run-wsl-linux-build-tests.ps1 [-Target All|Asan|Tsan]
                                  [-Configuration Debug|Release]
                                  [-ProjectRoot <path>]

Targets:
  All  Run ASan + UBSan and TSan (default)
  Asan Run Linux ASan + UBSan
  Tsan Run Linux TSan
"@ | Write-Host
    exit 0
}

. "$PSScriptRoot\build-test-common.ps1"

$profiles = switch ($Target) {
    "All"  { @("linux-asan", "linux-tsan") }
    "Asan" { @("linux-asan") }
    "Tsan" { @("linux-tsan") }
}

if (-not (Invoke-BuildTestProfiles -Profiles $profiles `
    -Configuration $Configuration -ProjectRoot $ProjectRoot)) {
    exit 1
}
