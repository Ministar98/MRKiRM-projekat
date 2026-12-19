$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "TestHelpers.ps1")

Initialize-TestEnvironment
Reset-TestResults

$protocols = @("IPv4", "IPv6")
$connectionCounts = @(1, 4, 16)

$modes = @(
    @{
        Name = "unlimited"
        Rate = 100
    },
    @{
        Name = "per-connection"
        Rate = 100
    },
    @{
        Name = "global"
        Rate = 100
    }
)

$script:RateResults = @()
$script:Measurements = @{}

$totalTimer = [System.Diagnostics.Stopwatch]::StartNew()

# ========================================
# Theoretical minimum transfer time
# ========================================

function Get-MinimumTransferTime {
    param(
        [string]$Mode,
        [long]$FileSize,
        [int]$Rate,
        [int]$Connections
    )

    if ($Mode -eq "unlimited") {
        return 0.0
    }

    $bytesPerSecond = [double]$Rate * 1024.0

    if ($Mode -eq "per-connection") {

        $largestSegment = [Math]::Ceiling(
            $FileSize / [double]$Connections
        )

        return (
            $largestSegment / $bytesPerSecond
        )
    }

    return (
        $FileSize / $bytesPerSecond
    )
}

# ========================================
# Individual rate limit test
# ========================================

function Invoke-RateScenario {
    param(
        [string]$Protocol,
        [string]$Mode,
        [int]$Rate,
        [string]$FileId,
        [int]$Connections,
        [int]$TimeoutSeconds = 90
    )

    $name = (
        "Rate_${Protocol}_${Mode}_${Rate}_" +
        "${FileId}_${Connections}"
    )

    Write-Host ""
    Write-Host "========================================"
    Write-Host "Scenario: $name"
    Write-Host "========================================"

    try {
        $source = Join-Path `
            $script:TestFilesDirectory "$FileId.txt"

        if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
            throw "Source file not found: $source"
        }

        $fileSize = (
            Get-Item -LiteralPath $source
        ).Length

        $minimumTime = Get-MinimumTransferTime `
            -Mode $Mode `
            -FileSize $fileSize `
            -Rate $Rate `
            -Connections $Connections

        $result = Invoke-DownloadTest `
            -Protocol $Protocol `
            -FileId $FileId `
            -Connections $Connections `
            -TimeoutSeconds $TimeoutSeconds `
            -LogName $name

        $elapsed = $result.ElapsedSeconds

        $throughput = 0.0

        if ($elapsed -gt 0) {
            $throughput = (
                ($fileSize / 1024.0) / $elapsed
            )
        }

        # Allow a small timing tolerance.
        # Process startup and reconstruction are included
        # in the externally measured elapsed time.

        $minimumAcceptedTime = $minimumTime * 0.90

        $timingValid = (
            ($elapsed -gt 0) -and
            ($elapsed -ge $minimumAcceptedTime)
        )

        $output = (
            $result.Output + "`n" +
            $result.ErrorOutput
        )

        $completionValid = (
            $output -match '(?im)Download completed'
        )

        $passed = (
            $result.Passed -and
            $timingValid -and
            $completionValid
        )

        $status = "FAIL"

        if ($passed) {
            $status = "PASS"
        }

        $measurement = [PSCustomObject]@{
            Protocol = $Protocol
            Mode = $Mode
            RateKiBps = $Rate
            FileId = $FileId
            FileSize = $fileSize
            Connections = $Connections
            ExitCode = $result.ExitCode
            TimedOut = $result.TimedOut
            TheoreticalMinimumSeconds = $minimumTime
            ElapsedSeconds = $elapsed
            ThroughputKiBps = $throughput
            TimingValid = $timingValid
            Integrity = $result.Integrity.Passed
            Cleanup = $result.Cleanup.Passed
            Completion = $completionValid
            Status = $status
        }

        $script:RateResults += $measurement

        $key = (
            "${Protocol}|${Mode}|${Rate}|" +
            "${FileId}|${Connections}"
        )

        $script:Measurements[$key] = $measurement

        Write-Host (
            "Theoretical minimum: {0:N3} s" -f
            $minimumTime
        )

        Write-Host (
            "Measured duration: {0:N3} s" -f
            $elapsed
        )

        Write-Host (
            "Measured throughput: {0:N2} KiB/s" -f
            $throughput
        )

        Add-TestResult `
            -Name $name `
            -Passed $passed `
            -Details (
                "$($result.Integrity.Details); " +
                "Timing valid: $timingValid; " +
                "Completion: $completionValid; " +
                "Cleanup: $($result.Cleanup.Passed)"
            )
    }
    catch {
        Add-TestResult `
            -Name $name `
            -Passed $false `
            -Details $_.Exception.Message
    }
}

# ========================================
# Compare transfer measurements
# ========================================

function Compare-RateMeasurements {
    param(
        [string]$Protocol
    )

    $checks = @(
        @{
            Name = "PerConnectionSpeedup"
            First = "${Protocol}|per-connection|100|OneMiB|1"
            Second = "${Protocol}|per-connection|100|OneMiB|4"
            MinimumRatio = 2.0
            MaximumRatio = [double]::PositiveInfinity
        },
        @{
            Name = "GlobalRateStability"
            First = "${Protocol}|global|100|OneMiB|1"
            Second = "${Protocol}|global|100|OneMiB|16"
            MinimumRatio = 0.70
            MaximumRatio = 1.30
        },
        @{
            Name = "UnlimitedVsLimited"
            First = "${Protocol}|per-connection|100|OneMiB|1"
            Second = "${Protocol}|unlimited|100|OneMiB|1"
            MinimumRatio = 2.0
            MaximumRatio = [double]::PositiveInfinity
        }
    )

    foreach ($check in $checks) {

        $name = "Compare_${Protocol}_$($check.Name)"

        try {
            if (
                (-not $script:Measurements.ContainsKey($check.First)) -or
                (-not $script:Measurements.ContainsKey($check.Second))
            ) {
                throw "Required measurements are unavailable."
            }

            $first = $script:Measurements[$check.First]
            $second = $script:Measurements[$check.Second]

            if (
                ($first.Status -ne "PASS") -or
                ($second.Status -ne "PASS")
            ) {
                throw "A prerequisite transfer test failed."
            }

            if ($second.ElapsedSeconds -le 0) {
                throw "Invalid measured duration."
            }

            $ratio = (
                $first.ElapsedSeconds /
                $second.ElapsedSeconds
            )

            $passed = (
                ($ratio -ge $check.MinimumRatio) -and
                ($ratio -le $check.MaximumRatio)
            )

            Add-TestResult `
                -Name $name `
                -Passed $passed `
                -Details (
                    "Measured time ratio: {0:N3}; " -f $ratio
                )
        }
        catch {
            Add-TestResult `
                -Name $name `
                -Passed $false `
                -Details $_.Exception.Message
        }
    }
}

# ========================================
# Main execution
# ========================================

Write-Host "========================================"
Write-Host "Fast Downloader - Rate Integration Tests"
Write-Host "========================================"

$server = $null

try {
    $initialCleanup = Test-TemporaryCleanup

    if (-not $initialCleanup.Passed) {
        throw "Temporary directories exist before testing."
    }

    $requiredFiles = @(
        @{ Id = "OneMiB"; Size = 1048576 },
        @{ Id = "RateStress"; Size = 131072 }
    )

    foreach ($file in $requiredFiles) {

        $path = Join-Path `
            $script:TestFilesDirectory "$($file.Id).txt"

        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            throw "Required test file not found: $path"
        }

        if ((Get-Item -LiteralPath $path).Length -ne $file.Size) {
            throw "Unexpected file size: $($file.Id)"
        }
    }

    # Standard transfer tests for all three server modes.

    foreach ($mode in $modes) {

        try {
            $server = Start-TestServer `
                -Mode $mode.Name `
                -Rate $mode.Rate `
                -LogName "RateServer_$($mode.Name)"

            foreach ($protocol in $protocols) {

                foreach ($connections in $connectionCounts) {

                    if ($server.Process.HasExited) {
                        throw "Server terminated unexpectedly."
                    }

                    Invoke-RateScenario `
                        -Protocol $protocol `
                        -Mode $mode.Name `
                        -Rate $mode.Rate `
                        -FileId "OneMiB" `
                        -Connections $connections `
                        -TimeoutSeconds 90
                }
            }

            if ($server.Process.HasExited) {
                throw "Server terminated before mode completion."
            }
        }
        finally {
            if ($null -ne $server) {

                Stop-TestServer -Handle $server

                $server = $null
            }

            Start-Sleep -Milliseconds 500
        }
    }

    # Low global rate with many segment connections.

    try {
        $server = Start-TestServer `
            -Mode "global" `
            -Rate 4 `
            -LogName "RateServer_GlobalStress"

        foreach ($protocol in $protocols) {

            if ($server.Process.HasExited) {
                throw "Stress server terminated unexpectedly."
            }

            Invoke-RateScenario `
                -Protocol $protocol `
                -Mode "global" `
                -Rate 4 `
                -FileId "RateStress" `
                -Connections 16 `
                -TimeoutSeconds 120
        }

        if ($server.Process.HasExited) {
            throw "Stress server terminated before completion."
        }
    }
    finally {
        if ($null -ne $server) {

            Stop-TestServer -Handle $server

            $server = $null
        }

        Start-Sleep -Milliseconds 500
    }

    # Verify expected relationships between server modes.

    foreach ($protocol in $protocols) {
        Compare-RateMeasurements -Protocol $protocol
    }

    $finalCleanup = Test-TemporaryCleanup

    if (-not $finalCleanup.Passed) {
        throw "Temporary directories remain after testing."
    }
}
catch {
    Add-TestResult `
        -Name "RateIntegrationEnvironment" `
        -Passed $false `
        -Details $_.Exception.Message
}
finally {
    if ($null -ne $server) {
        Stop-TestServer -Handle $server
    }

    $totalTimer.Stop()

    Write-TestSummary `
        -Title "Rate integration test results"

    Export-TestResults `
        -Name "RateLimitIntegration"

    if ($script:RateResults.Count -gt 0) {

        $path = Join-Path `
            $script:TestLogsDirectory `
            "RateLimitMeasurements.csv"

        $script:RateResults |
            Export-Csv `
                -LiteralPath $path `
                -NoTypeInformation `
                -Encoding UTF8

        Write-Host "Measurements saved to: $path"
    }

    Write-Host (
        "Total duration: {0:N2} seconds" -f
        $totalTimer.Elapsed.TotalSeconds
    )
}

if (
    ($script:TestFailed -gt 0) -or
    ($script:TestPassed -ne 26) -or
    ($script:RateResults.Count -ne 20)
) {
    exit 1
}

exit 0