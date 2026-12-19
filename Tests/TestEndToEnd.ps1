$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "TestHelpers.ps1")

Initialize-TestEnvironment
Reset-TestResults

$protocols = @("IPv4", "IPv6")

$files = @(
    @{ Id = "Small";      Size = 52 },
    @{ Id = "TestFile";   Size = 16384 },
    @{ Id = "RandomFile"; Size = 1000003 },
    @{ Id = "OneMiB";     Size = 1048576 },
    @{ Id = "FiveMiB";    Size = 5242880 },
    @{ Id = "TenMiB";     Size = 10485760 }
)

$connectionCounts = @(1, 2, 4, 8, 16)

$expectedScenarios = (
    $protocols.Count *
    $files.Count *
    $connectionCounts.Count
)

$server = $null
$executedScenarios = 0
$verifiedBytes = [long]0

$downloadResults = @()

$totalTimer = [System.Diagnostics.Stopwatch]::StartNew()

Write-Host "========================================"
Write-Host "Fast Downloader - End-to-End Tests"
Write-Host "========================================"
Write-Host "Protocols: $($protocols -join ', ')"
Write-Host "Files: $($files.Count)"
Write-Host "Connection counts: $($connectionCounts -join ', ')"
Write-Host "Expected scenarios: $expectedScenarios"
Write-Host "Server mode: unlimited"

try {
    # Validate the test environment before starting the server.

    $initialCleanup = Test-TemporaryCleanup

    if (-not $initialCleanup.Passed) {
        throw "Temporary directories exist before testing."
    }

    foreach ($file in $files) {

        $source = Join-Path `
            $script:TestFilesDirectory `
            "$($file.Id).txt"

        if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
            throw "Required test file not found: $source"
        }

        $actualSize = (
            Get-Item -LiteralPath $source
        ).Length

        if ($actualSize -ne $file.Size) {
            throw (
                "Invalid source file size: $($file.Id). " +
                "Expected: $($file.Size). Actual: $actualSize."
            )
        }
    }

    # Use one server instance for the entire test matrix.

    $server = Start-TestServer `
        -Mode "unlimited" `
        -LogName "EndToEnd_Server"

    foreach ($protocol in $protocols) {

        Write-Host ""
        Write-Host "========================================"
        Write-Host "Protocol: $protocol"
        Write-Host "========================================"

        foreach ($file in $files) {

            foreach ($connections in $connectionCounts) {

                $executedScenarios++

                $name = "E2E_${protocol}_$($file.Id)_$connections"

                Write-Host ""
                Write-Host (
                    "Scenario $executedScenarios / " +
                    "$expectedScenarios"
                )

                Write-Host "Protocol: $protocol"
                Write-Host "File: $($file.Id)"
                Write-Host "Connections: $connections"

                try {
                    if ($server.Process.HasExited) {
                        throw "Server terminated unexpectedly."
                    }

                    $result = Invoke-DownloadTest `
                        -Protocol $protocol `
                        -FileId $file.Id `
                        -Connections $connections `
                        -TimeoutSeconds 60 `
                        -LogName $name

                    $output = (
                        $result.Output + "`n" +
                        $result.ErrorOutput
                    )

                    # Verify the application-level completion
                    # and statistics messages.

                    $completionValid = (
                        $output -match '(?im)Download completed'
                    )

                    $expectedConnections = [Math]::Min(
                        [long]$file.Size,
                        [long]$connections
                    )

                    $segmentCountValid = $false

                    if (
                        $output -match
                        '(?im)Active segment requests:\s*(\d+)'
                    ) {
                        $actualConnections = [int]$Matches[1]

                        $segmentCountValid = (
                            $actualConnections -eq
                            $expectedConnections
                        )
                    }

                    $progressValid = (
                        $output -match '(?im)Progress:\s*100%'
                    )

                    $timeValid = (
                        $result.ElapsedSeconds -gt 0
                    )

                    $serverAlive = (
                        -not $server.Process.HasExited
                    )

                    $passed = (
                        $result.Passed -and
                        $completionValid -and
                        $segmentCountValid -and
                        $progressValid -and
                        $timeValid -and
                        $serverAlive
                    )

                    if ($passed) {
                        $verifiedBytes += [long]$file.Size
                    }

                    $status = "FAIL"

                    if ($passed) {
                        $status = "PASS"
                    }

                    $downloadResults += [PSCustomObject]@{
                        Protocol = $protocol
                        FileId = $file.Id
                        FileSize = $file.Size
                        RequestedConnections = $connections
                        ExpectedSegments = $expectedConnections
                        ExitCode = $result.ExitCode
                        TimedOut = $result.TimedOut
                        Integrity = $result.Integrity.Passed
                        Cleanup = $result.Cleanup.Passed
                        CompletionMessage = $completionValid
                        SegmentCountValid = $segmentCountValid
                        ProgressValid = $progressValid
                        ServerAlive = $serverAlive
                        ElapsedSeconds = $result.ElapsedSeconds
                        Status = $status
                    }

                    Add-TestResult `
                        -Name $name `
                        -Passed $passed `
                        -Details (
                            "$($result.Integrity.Details); " +
                            "Segments: $segmentCountValid; " +
                            "Completion: $completionValid; " +
                            "Progress: $progressValid; " +
                            "Cleanup: $($result.Cleanup.Passed); " +
                            "Server alive: $serverAlive"
                        )
                }
                catch {
                    Add-TestResult `
                        -Name $name `
                        -Passed $false `
                        -Details $_.Exception.Message

                    $downloadResults += [PSCustomObject]@{
                        Protocol = $protocol
                        FileId = $file.Id
                        FileSize = $file.Size
                        RequestedConnections = $connections
                        ExpectedSegments = $connections
                        ExitCode = $null
                        TimedOut = $null
                        Integrity = $false
                        Cleanup = $null
                        CompletionMessage = $false
                        SegmentCountValid = $false
                        ProgressValid = $false
                        ServerAlive = $null
                        ElapsedSeconds = $null
                        Status = "FAIL"
                    }
                }
            }
        }
    }

    if ($executedScenarios -ne $expectedScenarios) {
        throw "Not all expected scenarios were executed."
    }

    if ($server.Process.HasExited) {
        throw "Server terminated before test completion."
    }

    $finalCleanup = Test-TemporaryCleanup

    if (-not $finalCleanup.Passed) {
        throw "Temporary directories remain after testing."
    }
}
catch {
    Add-TestResult `
        -Name "EndToEndEnvironment" `
        -Passed $false `
        -Details $_.Exception.Message
}
finally {
    if ($null -ne $server) {
        Stop-TestServer -Handle $server
    }

    $totalTimer.Stop()

    Write-TestSummary `
        -Title "End-to-end test results"

    Export-TestResults `
        -Name "EndToEnd"

    if ($downloadResults.Count -gt 0) {

        $matrixPath = Join-Path `
            $script:TestLogsDirectory `
            "EndToEndMatrix.csv"

        $downloadResults |
            Export-Csv `
                -LiteralPath $matrixPath `
                -NoTypeInformation `
                -Encoding UTF8

        Write-Host "Test matrix saved to: $matrixPath"
    }

    Write-Host ""
    Write-Host "Expected scenarios: $expectedScenarios"
    Write-Host "Executed scenarios: $executedScenarios"
    Write-Host "Verified bytes: $verifiedBytes"

    Write-Host (
        "Verified data: {0:N2} MiB" -f
        ($verifiedBytes / 1MB)
    )

    Write-Host (
        "Total duration: {0:N2} seconds" -f
        $totalTimer.Elapsed.TotalSeconds
    )
}

if (
    ($script:TestFailed -gt 0) -or
    ($executedScenarios -ne $expectedScenarios) -or
    ($script:TestPassed -ne $expectedScenarios)
) {
    exit 1
}

exit 0