
param(
    [ValidateRange(1, 10)]
    [int]$Repetitions = 3,

    [ValidateRange(4, 1024)]
    [int]$Rate = 100
)

$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "..\Tests\TestHelpers.ps1")

Initialize-TestEnvironment

$resultsDirectory = Join-Path $script:BuildDirectory "BenchmarkResults"

New-Item -ItemType Directory `
    -Path $resultsDirectory `
    -Force | Out-Null

$timestamp = Get-Date -Format "yyyyMMdd_HHmmss"

$resultsPath = Join-Path `
    $resultsDirectory `
    "PerformanceMeasurements_$timestamp.csv"

$protocols = @("IPv4", "IPv6")

$modes = @(
    "unlimited",
    "per-connection",
    "global"
)

$connectionCounts = @(1, 2, 4, 8, 16)

$testFiles = @(
    [PSCustomObject]@{
        FileId = "OneMiB"
        Size = 1048576
    },
    [PSCustomObject]@{
        FileId = "FiveMiB"
        Size = 5242880
    },
    [PSCustomObject]@{
        FileId = "TenMiB"
        Size = 10485760
    }
)

$totalMeasurements = (
    $protocols.Count *
    $modes.Count *
    $connectionCounts.Count *
    $testFiles.Count *
    $Repetitions
)

$measurementNumber = 0
$passedMeasurements = 0
$failedMeasurements = 0

$server = $null
$benchmarkCompleted = $false

$benchmarkTimer = [System.Diagnostics.Stopwatch]::StartNew()

function Get-TheoreticalTime {
    param(
        [string]$Mode,
        [long]$FileSize,
        [int]$Connections,
        [int]$RateKiB
    )

    $rateBytes = $RateKiB * 1024.0

    switch ($Mode) {
        "unlimited" {
            return 0.0
        }

        "per-connection" {
            $largestSegment = [Math]::Ceiling(
                $FileSize / [double]$Connections
            )

            return ($largestSegment / $rateBytes)
        }

        "global" {
            return ($FileSize / $rateBytes)
        }
    }
}

function Invoke-BenchmarkMeasurement {
    param(
        [string]$Mode,
        [string]$Protocol,
        [string]$FileId,
        [long]$FileSize,
        [int]$Connections,
        [int]$Repetition,
        [int]$RateKiB,
        [int]$Number
    )

    $theoreticalTime = Get-TheoreticalTime `
        -Mode $Mode `
        -FileSize $FileSize `
        -Connections $Connections `
        -RateKiB $RateKiB

    $timeoutSeconds = [int][Math]::Max(
        120,
        [Math]::Ceiling($theoreticalTime * 2 + 30)
    )

    $logName = (
        "Benchmark_{0}_{1}_{2}_{3}_{4}_{5}" -f
        $timestamp,
        $Mode,
        $Protocol,
        $FileId,
        $Connections,
        $Repetition
    )

    $result = Invoke-DownloadTest `
        -Protocol $Protocol `
        -FileId $FileId `
        -Connections $Connections `
        -TimeoutSeconds $timeoutSeconds `
        -LogName $logName

    $elapsed = [double]$result.ElapsedSeconds

    $integrityValid = [bool]$result.Integrity.Passed
    $cleanupValid = [bool]$result.Cleanup.Passed

$completionReported = (
    ($result.Output -match "Download completed successfully") -or
    ($result.ErrorOutput -match "Download completed successfully")
)
    $timingValid = ($elapsed -gt 0)

    if ($theoreticalTime -gt 0) {
        $timingValid = (
            $timingValid -and
            ($elapsed -ge ($theoreticalTime * 0.90))
        )
    }

    $passed = (
        $result.Passed -and
        $integrityValid -and
        $cleanupValid -and
        $completionReported -and
        $timingValid
    )

    $throughputKiB = $null
    $throughputMbps = $null

    if ($passed -and ($elapsed -gt 0)) {
        $throughputKiB = (
            $FileSize / 1024.0 / $elapsed
        )

        $throughputMbps = (
            $FileSize * 8.0 / $elapsed / 1000000.0
        )
    }

    $configuredRate = $RateKiB

    if ($Mode -eq "unlimited") {
        $configuredRate = 0
    }

    $status = "FAIL"

    if ($passed) {
        $status = "PASS"
    }

    return [PSCustomObject][ordered]@{
        Measurement = $Number
        Timestamp = (Get-Date -Format "yyyy-MM-dd HH:mm:ss")
        Mode = $Mode
        Protocol = $Protocol
        FileId = $FileId
        FileSizeBytes = $FileSize
        Connections = $Connections
        Repetition = $Repetition
        RateKiBPerSecond = $configuredRate
        TheoreticalTimeSeconds = $theoreticalTime
        ElapsedSeconds = $elapsed
        ThroughputKiBPerSecond = $throughputKiB
        ThroughputMbps = $throughputMbps
        IntegrityValid = $integrityValid
        CleanupValid = $cleanupValid
        CompletionReported = $completionReported
        TimingValid = $timingValid
        ExitCode = $result.ExitCode
        TimedOut = $result.TimedOut
        Status = $status
        StdoutPath = $result.StdoutPath
        StderrPath = $result.StderrPath
    }
}

Write-Host ""
Write-Host "========================================"
Write-Host "Fast Downloader - Performance Benchmarks"
Write-Host "========================================"
Write-Host "Repetitions: $Repetitions"
Write-Host "Rate limit: $Rate KiB/s"
Write-Host "Total measurements: $totalMeasurements"
Write-Host "Results: $resultsPath"
Write-Host ""

try {
    if (
        (Test-ServerPort -Address "127.0.0.1") -or
        (Test-ServerPort -Address "::1")
    ) {
        throw "Port 27015 is already in use."
    }

    $initialCleanup = Test-TemporaryCleanup

    if (-not $initialCleanup.Passed) {
        throw "Temporary download directories already exist."
    }

    foreach ($file in $testFiles) {
        $sourcePath = Join-Path `
            $script:TestFilesDirectory `
            "$($file.FileId).txt"

        if (-not (Test-Path -LiteralPath $sourcePath)) {
            throw "Missing test file: $sourcePath"
        }

        $actualSize = (
            Get-Item -LiteralPath $sourcePath
        ).Length

        if ($actualSize -ne $file.Size) {
            throw "Invalid test file size: $sourcePath"
        }
    }

    foreach ($mode in $modes) {
        Write-Host ""
        Write-Host "========================================"
        Write-Host "Server mode: $mode"
        Write-Host "========================================"

        try {
            $server = Start-TestServer `
                -Mode $mode `
                -Rate $Rate `
                -LogName "Benchmark_${timestamp}_${mode}_Server"

            foreach ($file in $testFiles) {
                foreach ($connections in $connectionCounts) {
                    for (
                        $repetition = 1;
                        $repetition -le $Repetitions;
                        $repetition++
                    ) {
                        # Alternate protocol order to reduce
                        # systematic ordering effects.

                        $protocolOrder = $protocols

                        if (($repetition % 2) -eq 0) {
                            $protocolOrder = @("IPv6", "IPv4")
                        }

                        foreach ($protocol in $protocolOrder) {
                            $measurementNumber++

                            if ($server.Process.HasExited) {
                                throw "Benchmark server terminated unexpectedly."
                            }

                            Write-Host ""
                            Write-Host (
                                "[{0}/{1}] {2} | {3} | {4} | Connections: {5} | Repetition: {6}" -f
                                $measurementNumber,
                                $totalMeasurements,
                                $mode,
                                $protocol,
                                $file.FileId,
                                $connections,
                                $repetition
                            )

                            $measurement = Invoke-BenchmarkMeasurement `
                                -Mode $mode `
                                -Protocol $protocol `
                                -FileId $file.FileId `
                                -FileSize $file.Size `
                                -Connections $connections `
                                -Repetition $repetition `
                                -RateKiB $Rate `
                                -Number $measurementNumber

                            $measurement |
                                Export-Csv `
                                    -LiteralPath $resultsPath `
                                    -NoTypeInformation `
                                    -Encoding UTF8 `
                                    -Append

                            if ($measurement.Status -eq "PASS") {
                                $passedMeasurements++

                                Write-Host (
                                    "[PASS] Time: {0:F3} s; Speed: {1:F2} KiB/s" -f
                                    $measurement.ElapsedSeconds,
                                    $measurement.ThroughputKiBPerSecond
                                ) -ForegroundColor Green
                            }
                            else {
                                $failedMeasurements++

                                Write-Host (
                                    "[FAIL] Exit code: {0}; Integrity: {1}; Cleanup: {2}; Timing: {3}" -f
                                    $measurement.ExitCode,
                                    $measurement.IntegrityValid,
                                    $measurement.CleanupValid,
                                    $measurement.TimingValid
                                ) -ForegroundColor Red

                                if (-not $measurement.CleanupValid) {
                                    throw "Temporary download cleanup failed."
                                }
                            }

                            if ($server.Process.HasExited) {
                                throw "Benchmark server terminated unexpectedly."
                            }

                            Start-Sleep -Milliseconds 500
                        }
                    }
                }
            }
        }
        finally {
            if ($null -ne $server) {
                Stop-TestServer -Handle $server
                $server = $null
            }

            Start-Sleep -Milliseconds 1000
        }
    }

    $finalCleanup = Test-TemporaryCleanup

    if (-not $finalCleanup.Passed) {
        throw "Temporary download cleanup failed."
    }

    $benchmarkCompleted = (
        $measurementNumber -eq $totalMeasurements
    )
}
catch {
    Write-Host ""
    Write-Host "[ERROR] $($_.Exception.Message)" `
        -ForegroundColor Red
}
finally {
    if ($null -ne $server) {
        Stop-TestServer -Handle $server
    }

    $benchmarkTimer.Stop()

    Write-Host ""
    Write-Host "========================================"
    Write-Host "Performance benchmark results"
    Write-Host "========================================"
    Write-Host "Expected:  $totalMeasurements"
    Write-Host "Executed:  $measurementNumber"
    Write-Host "Passed:    $passedMeasurements"
    Write-Host "Failed:    $failedMeasurements"
    Write-Host "Completed: $benchmarkCompleted"

    Write-Host (
        "Duration: {0:F2} minutes" -f
        $benchmarkTimer.Elapsed.TotalMinutes
    )

    Write-Host "Results: $resultsPath"
    Write-Host "========================================"
}

if (
    (-not $benchmarkCompleted) -or
    ($failedMeasurements -gt 0) -or
    ($passedMeasurements -ne $totalMeasurements)
) {
    exit 1
}

exit 0
