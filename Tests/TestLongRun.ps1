param(
    [ValidateRange(1, 20)]
    [int]$DurationMinutes = 10
)

$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "TestHelpers.ps1")

Initialize-TestEnvironment
Reset-TestResults

$script:ResourceSamples = @()
$script:LongRunResults = @()

$script:VerifiedBytes = [long]0
$script:VerifiedDownloads = 0

$server = $null

$scenarios = @(
    @{ Protocol = "IPv4"; FileId = "OneMiB";     Connections = 1 },
    @{ Protocol = "IPv6"; FileId = "OneMiB";     Connections = 4 },
    @{ Protocol = "IPv4"; FileId = "FiveMiB";    Connections = 8 },
    @{ Protocol = "IPv6"; FileId = "FiveMiB";    Connections = 16 },
    @{ Protocol = "IPv4"; FileId = "TenMiB";     Connections = 16 },
    @{ Protocol = "IPv6"; FileId = "TenMiB";     Connections = 8 },
    @{ Protocol = "IPv4"; FileId = "RandomFile"; Connections = 4 },
    @{ Protocol = "IPv6"; FileId = "RandomFile"; Connections = 1 }
)

$totalTimer = [System.Diagnostics.Stopwatch]::StartNew()

# ========================================
# Server resource monitoring
# ========================================

function Get-ServerResourceSample {
    param(
        $ServerHandle,
        [int]$Iteration,
        [string]$Stage
    )

    if ($ServerHandle.Process.HasExited) {
        throw "Server terminated unexpectedly."
    }

    $process = $ServerHandle.Process

    $process.Refresh()

    $sample = [PSCustomObject]@{
        Timestamp = (Get-Date).ToString("o")
        Iteration = $Iteration
        Stage = $Stage
        ProcessId = $process.Id
        WorkingSetBytes = [long]$process.WorkingSet64
        PrivateMemoryBytes = [long]$process.PrivateMemorySize64
        HandleCount = $process.HandleCount
        ThreadCount = $process.Threads.Count
    }

    $script:ResourceSamples += $sample

Write-Host (
    (
        "Resources: Private={0:N2} MiB; " +
        "WorkingSet={1:N2} MiB; Handles={2}; Threads={3}"
    ) -f
    ($sample.PrivateMemoryBytes / 1MB),
    ($sample.WorkingSetBytes / 1MB),
    $sample.HandleCount,
    $sample.ThreadCount
)

    return $sample
}

# ========================================
# Verify that server connections are closed
# ========================================

function Wait-ServerIdle {
    param(
        $ServerHandle,
        [int]$TimeoutSeconds = 10
    )

    $timer = [System.Diagnostics.Stopwatch]::StartNew()

    while ($timer.Elapsed.TotalSeconds -lt $TimeoutSeconds) {

        if ($ServerHandle.Process.HasExited) {
            return $false
        }

        $connections = @(
            Get-NetTCPConnection `
                -LocalPort $script:ServerPort `
                -State Established `
                -ErrorAction SilentlyContinue |
                Where-Object {
                    $_.OwningProcess -eq $ServerHandle.Process.Id
                }
        )

        if ($connections.Count -eq 0) {
            return $true
        }

        Start-Sleep -Milliseconds 250
    }

    return $false
}

# ========================================
# Individual long-run download
# ========================================

function Invoke-LongRunDownload {
    param(
        $Scenario,
        [int]$Iteration,
        [int]$ScenarioIndex,
        $ServerHandle
    )

    $name = (
        "LongRun_${Iteration}_${ScenarioIndex}_" +
        "$($Scenario.Protocol)_$($Scenario.FileId)"
    )

    try {
        if ($ServerHandle.Process.HasExited) {
            throw "Server terminated unexpectedly."
        }

        $result = Invoke-DownloadTest `
            -Protocol $Scenario.Protocol `
            -FileId $Scenario.FileId `
            -Connections $Scenario.Connections `
            -TimeoutSeconds 90 `
            -LogName $name

        $idle = Wait-ServerIdle `
            -ServerHandle $ServerHandle

        $serverAlive = (
            -not $ServerHandle.Process.HasExited
        )

        $passed = (
            $result.Passed -and
            $idle -and
            $serverAlive
        )

        $status = "FAIL"

        if ($passed) {
            $status = "PASS"

            $script:VerifiedDownloads++

            $source = Join-Path `
                $script:TestFilesDirectory `
                "$($Scenario.FileId).txt"

            $script:VerifiedBytes += [long](
                Get-Item -LiteralPath $source
            ).Length
        }

        $script:LongRunResults += [PSCustomObject]@{
            Iteration = $Iteration
            ScenarioIndex = $ScenarioIndex
            Protocol = $Scenario.Protocol
            FileId = $Scenario.FileId
            Connections = $Scenario.Connections
            ExitCode = $result.ExitCode
            ElapsedSeconds = $result.ElapsedSeconds
            Integrity = $result.Integrity.Passed
            Cleanup = $result.Cleanup.Passed
            ServerIdle = $idle
            ServerAlive = $serverAlive
            Status = $status
        }

        Add-TestResult `
            -Name $name `
            -Passed $passed `
            -Details (
                "$($result.Integrity.Details); " +
                "Server idle: $idle; " +
                "Cleanup: $($result.Cleanup.Passed); " +
                "Server alive: $serverAlive"
            )

        return $passed
    }
    catch {
        Add-TestResult `
            -Name $name `
            -Passed $false `
            -Details $_.Exception.Message

        return $false
    }
}

# ========================================
# Resource growth assessment
# ========================================

function Test-ResourceGrowth {
    param(
        $Baseline,
        $Final
    )

    $privateGrowth = (
        $Final.PrivateMemoryBytes -
        $Baseline.PrivateMemoryBytes
    )

    $workingSetGrowth = (
        $Final.WorkingSetBytes -
        $Baseline.WorkingSetBytes
    )

    $handleGrowth = (
        $Final.HandleCount -
        $Baseline.HandleCount
    )

    $threadGrowth = (
        $Final.ThreadCount -
        $Baseline.ThreadCount
    )

    # Preliminary resource growth limits.
    # These are diagnostic thresholds, not proof
    # of the absence of memory or resource leaks.

    $privateLimit = 32MB
    $handleLimit = 32
    $threadLimit = 4

    $privateValid = (
        $privateGrowth -le $privateLimit
    )

    $handleValid = (
        $handleGrowth -le $handleLimit
    )

    $threadValid = (
        $threadGrowth -le $threadLimit
    )

    Write-Host ""
    Write-Host "Resource growth after warm-up"

    Write-Host (
        "Private memory growth: {0:N2} MiB" -f
        ($privateGrowth / 1MB)
    )

    Write-Host (
        "Working set growth: {0:N2} MiB" -f
        ($workingSetGrowth / 1MB)
    )

    Write-Host "Handle growth: $handleGrowth"
    Write-Host "Thread growth: $threadGrowth"

    Add-TestResult `
        -Name "LongRun_PrivateMemory" `
        -Passed $privateValid `
        -Details (
            "Growth: $privateGrowth bytes; " +
            "Limit: $privateLimit bytes"
        )

    Add-TestResult `
        -Name "LongRun_HandleCount" `
        -Passed $handleValid `
        -Details (
            "Growth: $handleGrowth; " +
            "Limit: $handleLimit"
        )

    Add-TestResult `
        -Name "LongRun_ThreadCount" `
        -Passed $threadValid `
        -Details (
            "Growth: $threadGrowth; " +
            "Limit: $threadLimit"
        )
}

# ========================================
# Low global rate and concurrent clients
# ========================================

function Invoke-GlobalContentionTest {

    $stressServer = $null
    $tasks = @()

    $name = "GlobalContention_32Connections"

    Write-Host ""
    Write-Host "========================================"
    Write-Host "Global rate contention test"
    Write-Host "========================================"
    Write-Host "Global rate: 4 KiB/s"
    Write-Host "Clients: IPv4 and IPv6"
    Write-Host "Connections per client: 16"

    try {
        $source = Join-Path `
            $script:TestFilesDirectory "RateStress.txt"

        if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
            throw "RateStress.txt not found."
        }

        if ((Get-Item -LiteralPath $source).Length -ne 131072) {
            throw "Unexpected RateStress.txt size."
        }

        $stressServer = Start-TestServer `
            -Mode "global" `
            -Rate 4 `
            -LogName "GlobalContention_Server"

        foreach ($protocol in @("IPv4", "IPv6")) {

            $destination = Get-DownloadPath `
                -Protocol $protocol `
                -FileId "RateStress"

            if (Test-Path -LiteralPath $destination) {
                Remove-Item -LiteralPath $destination -Force
            }

            $tasks += [PSCustomObject]@{
                Protocol = $protocol
                Destination = $destination
                Handle = $null
            }
        }

        foreach ($task in $tasks) {

            $executable = Get-ClientExecutable `
                -Protocol $task.Protocol

            $task.Handle = Start-TestProcess `
                -Executable $executable `
                -Arguments @(
                    "download",
                    "RateStress",
                    "16"
                ) `
                -LogName "GlobalContention_$($task.Protocol)"
        }

        $timer = [System.Diagnostics.Stopwatch]::StartNew()

        $peakConnections = 0
        $peakClients = 0

        while ($true) {

            if ($stressServer.Process.HasExited) {
                throw "Stress server terminated unexpectedly."
            }

            $running = @(
                $tasks |
                    Where-Object {
                        -not $_.Handle.Process.HasExited
                    }
            ).Count

            if ($running -gt $peakClients) {
                $peakClients = $running
            }

            if ($running -eq 0) {
                break
            }

            $connections = @(
                Get-NetTCPConnection `
                    -LocalPort $script:ServerPort `
                    -State Established `
                    -ErrorAction SilentlyContinue |
                    Where-Object {
                        $_.OwningProcess -eq $stressServer.Process.Id
                    }
            ).Count

            if ($connections -gt $peakConnections) {
                $peakConnections = $connections
            }

            if ($timer.Elapsed.TotalSeconds -gt 120) {
                throw "Global contention scenario timed out."
            }

            Start-Sleep -Milliseconds 250
        }

        $timer.Stop()

        $allPassed = $true

        foreach ($task in $tasks) {

            $handle = $task.Handle
            $task.Handle = $null

            $result = Wait-TestProcess `
                -Handle $handle `
                -TimeoutSeconds 5

            $integrity = Test-FileIntegrity `
                -Source $source `
                -Destination $task.Destination

            $clientPassed = (
                (-not $result.TimedOut) -and
                ($null -ne $result.ExitCode) -and
                ($result.ExitCode -eq 0) -and
                $integrity.Passed
            )

            if (-not $clientPassed) {
                $allPassed = $false
            }

            Add-TestResult `
                -Name "GlobalContention_$($task.Protocol)" `
                -Passed $clientPassed `
                -Details (
                    "Exit code: $($result.ExitCode); " +
                    "$($integrity.Details)"
                )
        }

        $cleanup = Test-TemporaryCleanup

        $idle = Wait-ServerIdle `
            -ServerHandle $stressServer

        $passed = (
            $allPassed -and
            ($peakClients -eq 2) -and
            ($peakConnections -eq 32) -and
            $cleanup.Passed -and
            $idle
        )

        Add-TestResult `
            -Name $name `
            -Passed $passed `
            -Details (
                "Peak clients: $peakClients/2; " +
                "Peak connections: $peakConnections/32; " +
                "Integrity: $allPassed; " +
                "Cleanup: $($cleanup.Passed); " +
                "Server idle: $idle"
            )

        # Check recovery without restarting the server.

        $recovery = Invoke-DownloadTest `
            -Protocol "IPv4" `
            -FileId "ExactBlock" `
            -Connections 1 `
            -TimeoutSeconds 30 `
            -LogName "GlobalContention_Recovery"

        $recoveryIdle = Wait-ServerIdle `
            -ServerHandle $stressServer

        Add-TestResult `
            -Name "GlobalContention_Recovery" `
            -Passed ($recovery.Passed -and $recoveryIdle) `
            -Details $recovery.Integrity.Details
    }
    catch {
        Add-TestResult `
            -Name $name `
            -Passed $false `
            -Details $_.Exception.Message
    }
    finally {
        foreach ($task in $tasks) {

            if ($null -ne $task.Handle) {

                Stop-TestProcess -Handle $task.Handle

                $task.Handle = $null
            }
        }

        if ($null -ne $stressServer) {
            Stop-TestServer -Handle $stressServer
        }

        Start-Sleep -Milliseconds 500
    }
}

# ========================================
# Main execution
# ========================================

Write-Host "========================================"
Write-Host "Fast Downloader - Long-Run Tests"
Write-Host "========================================"
Write-Host "Minimum duration: $DurationMinutes minutes"

$iteration = 0
$baseline = $null
$finalSample = $null

try {
    if (-not (
        Get-Command Get-NetTCPConnection `
            -ErrorAction SilentlyContinue
    )) {
        throw "Get-NetTCPConnection is unavailable."
    }

    $initialCleanup = Test-TemporaryCleanup

    if (-not $initialCleanup.Passed) {
        throw "Temporary directories exist before testing."
    }

    $server = Start-TestServer `
        -Mode "per-connection" `
        -Rate 256 `
        -LogName "LongRun_Server"

    $startupSample = Get-ServerResourceSample `
        -ServerHandle $server `
        -Iteration 0 `
        -Stage "Startup"

    $runTimer = [System.Diagnostics.Stopwatch]::StartNew()

    do {
        $iteration++

        Write-Host ""
        Write-Host "========================================"
        Write-Host "Long-run iteration: $iteration"
        Write-Host "========================================"

        $scenarioIndex = 0

        foreach ($scenario in $scenarios) {

            $scenarioIndex++

            $downloadPassed = Invoke-LongRunDownload `
                -Scenario $scenario `
                -Iteration $iteration `
                -ScenarioIndex $scenarioIndex `
                -ServerHandle $server

            if (-not $downloadPassed) {
                throw "Long-run download failed."
            }
        }

        $sample = Get-ServerResourceSample `
            -ServerHandle $server `
            -Iteration $iteration `
            -Stage "IterationCompleted"

        if ($iteration -eq 1) {

            # Use the first completed cycle as the
            # resource baseline after warm-up.

            $baseline = $sample
        }

        Write-Host (
            "Elapsed: {0:N2} / {1} minutes" -f
            $runTimer.Elapsed.TotalMinutes,
            $DurationMinutes
        )

    } while (
        ($runTimer.Elapsed.TotalMinutes -lt $DurationMinutes) -or
        ($iteration -lt 2)
    )

    $runTimer.Stop()

    $finalSample = Get-ServerResourceSample `
        -ServerHandle $server `
        -Iteration $iteration `
        -Stage "Final"

    Test-ResourceGrowth `
        -Baseline $baseline `
        -Final $finalSample

    $durationValid = (
        $runTimer.Elapsed.TotalMinutes -ge $DurationMinutes
    )

    $downloadCountValid = (
        $script:VerifiedDownloads -eq
        ($iteration * $scenarios.Count)
    )

    $cleanup = Test-TemporaryCleanup

    $idle = Wait-ServerIdle `
        -ServerHandle $server

    Add-TestResult `
        -Name "LongRun_ContinuousOperation" `
        -Passed (
            $durationValid -and
            $downloadCountValid -and
            $cleanup.Passed -and
            $idle -and
            (-not $server.Process.HasExited)
        ) `
        -Details (
            "Iterations: $iteration; " +
            "Verified downloads: $script:VerifiedDownloads; " +
            "Duration valid: $durationValid; " +
            "Cleanup: $($cleanup.Passed)"
        )

    Stop-TestServer -Handle $server

    $server = $null

    Start-Sleep -Milliseconds 500

    Invoke-GlobalContentionTest
}
catch {
    Add-TestResult `
        -Name "LongRunEnvironment" `
        -Passed $false `
        -Details $_.Exception.Message
}
finally {
    if ($null -ne $server) {
        Stop-TestServer -Handle $server
    }

    $totalTimer.Stop()

    Write-TestSummary `
        -Title "Long-run test results"

    Export-TestResults `
        -Name "LongRun"

    if ($script:ResourceSamples.Count -gt 0) {

        $resourcePath = Join-Path `
            $script:TestLogsDirectory `
            "LongRunResources.csv"

        $script:ResourceSamples |
            Export-Csv `
                -LiteralPath $resourcePath `
                -NoTypeInformation `
                -Encoding UTF8

        Write-Host "Resource samples: $resourcePath"
    }

    if ($script:LongRunResults.Count -gt 0) {

        $resultsPath = Join-Path `
            $script:TestLogsDirectory `
            "LongRunDownloads.csv"

        $script:LongRunResults |
            Export-Csv `
                -LiteralPath $resultsPath `
                -NoTypeInformation `
                -Encoding UTF8

        Write-Host "Download results: $resultsPath"
    }

    Write-Host ""
    Write-Host "Completed iterations: $iteration"
    Write-Host "Verified downloads: $script:VerifiedDownloads"
    Write-Host "Verified bytes: $script:VerifiedBytes"

    Write-Host (
        "Verified data: {0:N2} MiB" -f
        ($script:VerifiedBytes / 1MB)
    )

    Write-Host (
        "Total duration: {0:N2} minutes" -f
        $totalTimer.Elapsed.TotalMinutes
    )
}

if ($script:TestFailed -gt 0) {
    exit 1
}

exit 0