# ==============================================================================
#  VIGIL - BUILD AND TEST SCRIPT HELPERS
# ==============================================================================
#  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
#  See LICENSE file in the project root for full license text.
# ==============================================================================

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Find-ProjectRoot {
    param([string]$StartPath = $PSScriptRoot)

    $directory = Get-Item -LiteralPath $StartPath
    while ($directory) {
        if (
            (Test-Path -LiteralPath (Join-Path $directory.FullName "CMakePresets.json")) -and
            (Test-Path -LiteralPath (Join-Path $directory.FullName "CMakeLists.txt"))
        ) {
            return $directory.FullName
        }
        $directory = $directory.Parent
    }

    throw "Could not find the project root from '$StartPath'."
}

function Invoke-NativeStep {
    param(
        [Parameter(Mandatory)][string]$FilePath,
        [Parameter(Mandatory)][string[]]$Arguments,
        [Parameter(Mandatory)][string]$LogPath
    )

    $output = @(& $FilePath @Arguments 2>&1)
    $exitCode = $LASTEXITCODE
    $output | Set-Content -LiteralPath $LogPath -Encoding UTF8

    if ($exitCode -ne 0) {
        Write-Host "  FAILED ($FilePath exited with $exitCode)" -ForegroundColor Red
        $output | Select-Object -Last 300 | ForEach-Object { Write-Host $_ }
    }

    return [pscustomobject]@{
        ExitCode = $exitCode
        LogPath  = $LogPath
    }
}

function Initialize-VsDeveloperEnvironment {
    if (Get-Command cl.exe -ErrorAction SilentlyContinue) {
        return
    }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path -LiteralPath $vswhere)) {
        throw "Could not find vswhere.exe or an active Visual Studio environment."
    }

    $installationPath = & $vswhere -latest -products * `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        -property installationPath
    if ($LASTEXITCODE -ne 0 -or -not $installationPath) {
        throw "Could not find a Visual Studio installation with C++ tools."
    }

    $devCmd = Join-Path $installationPath "Common7\Tools\VsDevCmd.bat"
    $environment = & $env:ComSpec /d /s /c "call `"$devCmd`" -no_logo -arch=x64 -host_arch=x64 >nul && set"
    if ($LASTEXITCODE -ne 0) {
        throw "Could not initialize the Visual Studio developer environment."
    }

    foreach ($line in $environment) {
        if ($line -match "^([^=]+)=(.*)$") {
            [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], "Process")
        }
    }
}

function Read-CtestReport {
    param([Parameter(Mandatory)][string]$JUnitPath)

    if (-not (Test-Path -LiteralPath $JUnitPath)) {
        return [pscustomobject]@{
            Total = 0; Passed = 0; Failed = 0; Skipped = 0; FailedTests = @()
        }
    }

    [xml]$report = Get-Content -LiteralPath $JUnitPath -Raw
    $testCases = @($report.SelectNodes("//testcase"))
    $failedTests = @(
        $testCases |
            Where-Object { $_.SelectSingleNode("failure") -or $_.SelectSingleNode("error") } |
            ForEach-Object {
                if ($_.classname) { "$($_.classname).$($_.name)" } else { $_.name }
            }
    )
    $skipped = @($testCases | Where-Object { $_.SelectSingleNode("skipped") }).Count

    return [pscustomobject]@{
        Total       = $testCases.Count
        Passed      = $testCases.Count - $failedTests.Count - $skipped
        Failed      = $failedTests.Count
        Skipped     = $skipped
        FailedTests = $failedTests
    }
}

function New-BuildTestJobs {
    param(
        [Parameter(Mandatory)][string[]]$Profiles,
        [Parameter(Mandatory)][string]$Configuration,
        [Parameter(Mandatory)][string]$ProjectRoot,
        [Parameter(Mandatory)][string]$LogsDirectory
    )

    $configurationName = $Configuration.ToLowerInvariant()
    $needsWsl = @($Profiles | Where-Object { $_ -like "linux-*" }).Count -gt 0
    $needsWindows = @($Profiles | Where-Object { $_ -like "windows-*" }).Count -gt 0
    $wslPrefix = @()
    $wslRoot = ""
    $wslCCompiler = ""
    $wslCxxCompiler = ""

    if ($needsWsl) {
        if (-not (Get-Command wsl.exe -ErrorAction SilentlyContinue)) {
            throw "wsl.exe is not available."
        }

        $windowsPathForWsl = $ProjectRoot.Replace("\", "/")
        $wslRootLines = @(& wsl.exe wslpath -a $windowsPathForWsl 2>&1)
        if ($LASTEXITCODE -ne 0) {
            throw "Could not translate '$ProjectRoot' to a WSL path."
        }
        $wslRoot = ($wslRootLines | Select-Object -Last 1).ToString().Trim()
        $wslPrefix = @("--cd", $wslRoot, "--exec")

        $compilers = @(& wsl.exe --exec sh -lc `
            'if command -v clang >/dev/null 2>&1 && command -v clang++ >/dev/null 2>&1; then printf "clang\nclang++"; elif command -v gcc >/dev/null 2>&1 && command -v g++ >/dev/null 2>&1; then printf "gcc\ng++"; else exit 1; fi' 2>&1)
        if ($LASTEXITCODE -ne 0 -or $compilers.Count -ne 2) {
            throw "WSL does not have Clang or GCC available."
        }
        $wslCCompiler = $compilers[0].ToString().Trim()
        $wslCxxCompiler = $compilers[1].ToString().Trim()
        Write-Host "WSL compiler: $wslCCompiler / $wslCxxCompiler" -ForegroundColor DarkCyan
    }

    if ($needsWindows) {
        if (-not (Get-Command cmake.exe -ErrorAction SilentlyContinue)) {
            throw "cmake.exe is not available in PATH."
        }
        Initialize-VsDeveloperEnvironment
    }

    $jobs = @()
    foreach ($profile in $Profiles) {
        switch ($profile) {
            "linux-asan" {
                $junit = Join-Path $LogsDirectory "wsl-linux-asan-ubsan.xml"
                $jobs += @{
                    Name = "WSL Linux ASan + UBSan"
                    ConfigureCommand = "wsl.exe"
                    ConfigureArguments = $wslPrefix + @("env", "CC=$wslCCompiler", "CXX=$wslCxxCompiler", "cmake", "--preset", "linux-asan", "--fresh")
                    BuildCommand = "wsl.exe"
                    BuildArguments = $wslPrefix + @("cmake", "--build", "--preset", "linux-asan-$configurationName", "--parallel")
                    TestCommand = "wsl.exe"
                    TestArguments = $wslPrefix + @("env", "ASAN_OPTIONS=detect_leaks=1:strict_string_checks=1:detect_stack_use_after_return=1", "UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1", "ctest", "--preset", "linux-asan-$configurationName", "--output-junit", "$wslRoot/build/test-matrix/wsl-linux-asan-ubsan.xml")
                    JUnitPath = $junit
                }
            }
            "linux-tsan" {
                $junit = Join-Path $LogsDirectory "wsl-linux-tsan.xml"
                $jobs += @{
                    Name = "WSL Linux TSan"
                    ConfigureCommand = "wsl.exe"
                    ConfigureArguments = $wslPrefix + @("env", "CC=$wslCCompiler", "CXX=$wslCxxCompiler", "cmake", "--preset", "linux-tsan", "--fresh")
                    BuildCommand = "wsl.exe"
                    BuildArguments = $wslPrefix + @("cmake", "--build", "--preset", "linux-tsan-$configurationName", "--parallel")
                    PostBuildDelaySeconds = 2
                    TestCommand = "wsl.exe"
                    TestArguments = $wslPrefix + @("env", "TSAN_OPTIONS=halt_on_error=1:second_deadlock_stack=1", "ctest", "--preset", "linux-tsan-$configurationName", "--output-junit", "$wslRoot/build/test-matrix/wsl-linux-tsan.xml")
                    JUnitPath = $junit
                }
            }
            "linux-consumer-source" {
                $junit = Join-Path $LogsDirectory "wsl-linux-consumer-source.xml"
                $jobs += @{
                    Name = "WSL Linux crash consumer"
                    ConfigureCommand = "wsl.exe"
                    ConfigureArguments = $wslPrefix + @("env", "CC=$wslCCompiler", "CXX=$wslCxxCompiler", "cmake", "--preset", "linux-consumer-source", "--fresh")
                    BuildCommand = "wsl.exe"
                    BuildArguments = $wslPrefix + @("cmake", "--build", "--preset", "linux-consumer-source-$configurationName", "--parallel")
                    TestCommand = "wsl.exe"
                    TestArguments = $wslPrefix + @("ctest", "--preset", "linux-consumer-source-$configurationName", "-L", "crash", "--output-junit", "$wslRoot/build/test-matrix/wsl-linux-consumer-source.xml")
                    JUnitPath = $junit
                }
            }
            "windows-static" {
                $junit = Join-Path $LogsDirectory "windows-static.xml"
                $jobs += @{
                    Name = "Windows static"
                    ConfigureCommand = "cmake.exe"
                    ConfigureArguments = @("--preset", "windows-vs-dev", "--fresh")
                    BuildCommand = "cmake.exe"
                    BuildArguments = @("--build", "--preset", "windows-vs-dev-$configurationName", "--parallel")
                    TestCommand = "ctest.exe"
                    TestArguments = @("--preset", "windows-vs-dev-$configurationName", "--output-junit", $junit)
                    JUnitPath = $junit
                }
            }
            "windows-shared" {
                $junit = Join-Path $LogsDirectory "windows-shared.xml"
                $jobs += @{
                    Name = "Windows shared"
                    ConfigureCommand = "cmake.exe"
                    ConfigureArguments = @("--preset", "windows-vs-dev-shared", "--fresh")
                    BuildCommand = "cmake.exe"
                    BuildArguments = @("--build", "--preset", "windows-vs-dev-shared-$configurationName", "--parallel")
                    TestCommand = "ctest.exe"
                    TestArguments = @("--preset", "windows-vs-dev-shared-$configurationName", "--output-junit", $junit)
                    JUnitPath = $junit
                }
            }
            "windows-ninja-asan" {
                $junit = Join-Path $LogsDirectory "windows-ninja-asan.xml"
                $jobs += @{
                    Name = "Windows Ninja ASan"
                    ConfigureCommand = "cmake.exe"
                    ConfigureArguments = @("--preset", "windows-ninja-asan", "--fresh")
                    BuildCommand = "cmake.exe"
                    BuildArguments = @("--build", "--preset", "windows-ninja-asan-$configurationName", "--parallel")
                    TestCommand = "ctest.exe"
                    TestArguments = @("--preset", "windows-ninja-asan-$configurationName", "--output-junit", $junit)
                    JUnitPath = $junit
                }
            }
            default {
                throw "Unknown profile '$profile'."
            }
        }
    }

    return $jobs
}

function Invoke-BuildTestJob {
    param(
        [Parameter(Mandatory)][hashtable]$Job,
        [Parameter(Mandatory)][string]$LogsDirectory,
        [Parameter(Mandatory)][string]$Configuration
    )

    Write-Host "`n[$($Job.Name)]" -ForegroundColor Cyan
    $safeName = $Job.Name -replace "[^a-zA-Z0-9-]", "-"

    $configure = Invoke-NativeStep -FilePath $Job.ConfigureCommand -Arguments $Job.ConfigureArguments `
        -LogPath (Join-Path $LogsDirectory "$safeName-configure.log")
    if ($configure.ExitCode -ne 0) {
        return [pscustomobject]@{
            Name = $Job.Name; Configuration = $Configuration
            ConfigurePassed = $false; BuildPassed = $false; TestPassed = $false
            Total = 0; Passed = 0; Failed = 0; Skipped = 0; FailedTests = @()
        }
    }
    Write-Host "  Configure: OK" -ForegroundColor Green

    $build = Invoke-NativeStep -FilePath $Job.BuildCommand -Arguments $Job.BuildArguments `
        -LogPath (Join-Path $LogsDirectory "$safeName-build.log")
    if ($build.ExitCode -ne 0) {
        return [pscustomobject]@{
            Name = $Job.Name; Configuration = $Configuration
            ConfigurePassed = $true; BuildPassed = $false; TestPassed = $false
            Total = 0; Passed = 0; Failed = 0; Skipped = 0; FailedTests = @()
        }
    }
    Write-Host "  Build: OK" -ForegroundColor Green

    if ($Job.ContainsKey("PostBuildDelaySeconds")) {
        Write-Host "  Waiting $($Job.PostBuildDelaySeconds)s for executable handles to release..." -ForegroundColor DarkGray
        Start-Sleep -Seconds $Job.PostBuildDelaySeconds
    }

    if (Test-Path -LiteralPath $Job.JUnitPath) {
        Remove-Item -LiteralPath $Job.JUnitPath -Force
    }
    $test = Invoke-NativeStep -FilePath $Job.TestCommand -Arguments $Job.TestArguments `
        -LogPath (Join-Path $LogsDirectory "$safeName-test.log")
    $report = Read-CtestReport -JUnitPath $Job.JUnitPath
    $testPassed = $test.ExitCode -eq 0 -and $report.Total -gt 0 -and $report.Failed -eq 0

    if ($testPassed) {
        Write-Host "  Tests: OK ($($report.Total) total, $($report.Passed) passed, $($report.Skipped) skipped)" -ForegroundColor Green
    }
    elseif ($report.FailedTests.Count -gt 0) {
        Write-Host "  Tests failed:" -ForegroundColor Red
        $report.FailedTests | ForEach-Object { Write-Host "    - $_" -ForegroundColor Red }
    }
    else {
        Write-Host "  Tests: FAILED (missing valid JUnit report or no discovered tests)" -ForegroundColor Red
    }

    return [pscustomobject]@{
        Name = $Job.Name; Configuration = $Configuration
        ConfigurePassed = $true; BuildPassed = $true; TestPassed = $testPassed
        Total = $report.Total; Passed = $report.Passed; Failed = $report.Failed
        Skipped = $report.Skipped; FailedTests = $report.FailedTests
    }
}

function Invoke-BuildTestProfiles {
    param(
        [Parameter(Mandatory)][string[]]$Profiles,
        [ValidateSet("Debug", "Release")][string]$Configuration = "Debug",
        [string]$ProjectRoot = ""
    )

    if ([System.Environment]::OSVersion.Platform -ne [System.PlatformID]::Win32NT) {
        throw "These scripts coordinate Windows and WSL and must run on Windows."
    }
    if ([string]::IsNullOrWhiteSpace($ProjectRoot)) {
        $ProjectRoot = Find-ProjectRoot
    }
    else {
        $ProjectRoot = (Resolve-Path -LiteralPath $ProjectRoot).Path
    }

    Set-Location -LiteralPath $ProjectRoot
    $logsDirectory = Join-Path $ProjectRoot "build\test-matrix"
    New-Item -ItemType Directory -Path $logsDirectory -Force | Out-Null

    $jobs = New-BuildTestJobs -Profiles $Profiles -Configuration $Configuration `
        -ProjectRoot $ProjectRoot -LogsDirectory $logsDirectory
    $results = @(
        foreach ($job in $jobs) {
            Invoke-BuildTestJob -Job $job -LogsDirectory $logsDirectory -Configuration $Configuration
        }
    )

    Write-Host "`n================ BUILD/TEST SUMMARY ================" -ForegroundColor Cyan
    $results |
        Format-Table -AutoSize Name, Configuration, ConfigurePassed, BuildPassed, TestPassed, Total, Passed, Failed, Skipped |
        Out-Host

    $failedJobs = @($results | Where-Object {
        -not $_.ConfigurePassed -or -not $_.BuildPassed -or -not $_.TestPassed
    })
    $totalTests = ($results | Measure-Object -Property Total -Sum).Sum
    $passedTests = ($results | Measure-Object -Property Passed -Sum).Sum
    $failedTests = ($results | Measure-Object -Property Failed -Sum).Sum
    $skippedTests = ($results | Measure-Object -Property Skipped -Sum).Sum

    Write-Host ("Jobs: {0}/{1} completed" -f ($results.Count - $failedJobs.Count), $results.Count)
    Write-Host ("Tests: {0} total, {1} passed, {2} failed, {3} skipped" -f $totalTests, $passedTests, $failedTests, $skippedTests)
    Write-Host "Logs: $logsDirectory"

    if ($failedJobs.Count -gt 0) {
        Write-Host "`nFailed matrix entries:" -ForegroundColor Red
        foreach ($result in $failedJobs) {
            Write-Host "  - $($result.Name)" -ForegroundColor Red
            foreach ($testName in $result.FailedTests) {
                Write-Host "      $testName" -ForegroundColor Red
            }
        }
        return $false
    }

    return $true
}
