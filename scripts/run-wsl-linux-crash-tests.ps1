# ==============================================================================
#  VIGIL - WSL/LINUX CONSUMER CRASH TEST RUNNER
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
Vigil - WSL/Linux source-consumer crash test runner

Usage:
  .\run-wsl-linux-crash-tests.ps1 [-Configuration Debug|Release]
                                  [-ProjectRoot <path>]

Uses the linux-consumer-source configure, build, and test presets.
"@ | Write-Host
    exit 0
}

. "$PSScriptRoot\build-test-common.ps1"

if (-not (Invoke-BuildTestProfiles -Profiles @("linux-consumer-source") `
    -Configuration $Configuration -ProjectRoot $ProjectRoot)) {
    exit 1
}
