# ==============================================================================
#  VIGIL - WINDOWS BUILD AND TEST RUNNER
# ==============================================================================
#  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
#  See LICENSE file in the project root for full license text.
# ==============================================================================

[CmdletBinding()]
param(
    [Alias("h", "?")][switch]$Help,
    [ValidateSet("All", "Static", "Shared", "NinjaAsan")][string]$Target = "All",
    [ValidateSet("Debug", "Release")][string]$Configuration = "Debug",
    [string]$ProjectRoot = ""
)

if ($Help) {
    @"
Vigil - Windows build and test runner

Usage:
  .\run-windows-build-tests.ps1 [-Target All|Static|Shared|NinjaAsan]
                                [-Configuration Debug|Release]
                                [-ProjectRoot <path>]
"@ | Write-Host
    exit 0
}

. "$PSScriptRoot\build-test-common.ps1"

$profiles = switch ($Target) {
    "All"       { @("windows-static", "windows-shared", "windows-ninja-asan") }
    "Static"    { @("windows-static") }
    "Shared"    { @("windows-shared") }
    "NinjaAsan" { @("windows-ninja-asan") }
}

if (-not (Invoke-BuildTestProfiles -Profiles $profiles `
    -Configuration $Configuration -ProjectRoot $ProjectRoot)) {
    exit 1
}
