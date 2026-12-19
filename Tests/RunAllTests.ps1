param(
    [ValidateSet("All", "Regression", "Integration")]
    [string]$Suite = "All",

    [switch]$SkipLongRun
)

$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "TestHelpers.ps1")

Initialize-TestEnvironment
Reset-TestResults

$totalTimer = [System.Diagnostics.Stopwatch]::StartNew()

# ========================================
# Test execution helpers
# ========================================

function Invoke-SuiteCase {
    param(
        [string]$Name,

        [scriptblock]$Action
    )

    Write-Host ""
    Write-Host "========================================"
    Write-Host "Running: $Name"
    Write-Host "========================================"

    try {
        & $Action
    }
    catch {
        Add-TestResult `
            -Name $Name `
            -Passed $false `
            -Details $_.Exception.Message
    }
}

function Invoke-ScriptTest {
    param(
        [string]$Name,

        [string]$ScriptName,

        [string[]]$ScriptArguments = @(),

        [int]$TimeoutSeconds = 120
    )

    $path = Join-Path $PSScriptRoot $ScriptName

    if (-not (Test-Path -LiteralPath $path)) {
        throw "Test script not found: $path"
    }

    $arguments = @(
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        ('"{0}"' -f $path)
    )

    $arguments += $ScriptArguments

    $result = Invoke-TestProcess `
        -Executable "powershell.exe" `
        -Arguments $arguments `
        -LogName $Name `
        -TimeoutSeconds $TimeoutSeconds

    $reportedFailure = (
        ($result.Stdout + "`n" + $result.Stderr) `
            -match '(?im)^\s*\[FAIL\]'
    )

    $passed = (
        (-not $result.TimedOut) -and
        ($null -ne $result.ExitCode) -and
        ($result.ExitCode -eq 0) -and
        (-not $reportedFailure)
    )

    Add-TestResult `
        -Name $Name `
        -Passed $passed `
        -Details (
            "Exit code: $($result.ExitCode); " +
            "Timeout: $($result.TimedOut); " +
            "Log: $($result.StdoutPath)"
        )
}

function Invoke-QtTest {
    param(
        [string]$Name,

        [int]$TimeoutSeconds = 120
    )

    $path = Join-Path `
        $script:BuildDirectory "Tests\release\$Name.exe"

    if (-not (Test-Path -LiteralPath $path)) {
        throw "QtTest executable not found: $path"
    }

    $result = Invoke-TestProcess `
        -Executable $path `
        -Arguments @("-txt") `
        -LogName $Name `
        -TimeoutSeconds $TimeoutSeconds

    $output = $result.Stdout + "`n" + $result.Stderr

    $totalsFound = $output -match `
        'Totals:\s+(\d+)\s+passed,\s+(\d+)\s+failed,\s+(\d+)\s+skipped,\s+(\d+)\s+blacklisted'

    $details = "QtTest totals not found."
    $totalsValid = $false

    if ($totalsFound) {
        $passedCount = [int]$Matches[1]
        $failedCount = [int]$Matches[2]
        $skippedCount = [int]$Matches[3]
        $blacklistedCount = [int]$Matches[4]

        $totalsValid = (
            ($passedCount -gt 0) -and
            ($failedCount -eq 0) -and
            ($skippedCount -eq 0) -and
            ($blacklistedCount -eq 0)
        )

        $details = (
            "$passedCount passed; " +
            "$failedCount failed; " +
            "$skippedCount skipped; " +
            "$blacklistedCount blacklisted"
        )
    }

    $passed = (
        (-not $result.TimedOut) -and
        ($null -ne $result.ExitCode) -and
        ($result.ExitCode -eq 0) -and
        $totalsValid
    )

    Add-TestResult `
        -Name $Name `
        -Passed $passed `
        -Details $details
}

# ========================================
# Server execution environment
# ========================================

function Invoke-WithServer {
    param(
        [ValidateSet("unlimited", "per-connection", "global")]
        [string]$Mode = "unlimited",

        [int]$Rate = 100,

        [string]$LogName,

        [scriptblock]$Action
    )

    $server = $null

    try {
        $server = Start-TestServer `
            -Mode $Mode `
            -Rate $Rate `
            -LogName $LogName

        & $Action

        if ($server.Process.HasExited) {
            throw "Server terminated unexpectedly."
        }
    }
    finally {
        if ($null -ne $server) {
            Stop-TestServer -Handle $server
        }

        Start-Sleep -Milliseconds 500
    }
}

# ========================================
# Simulated server tests
# ========================================

function Invoke-MockClientTest {
    param(
        [ValidateSet("IPv4", "IPv6")]
        [string]$Protocol,

        [string]$Scenario
    )

    $name = "Mock_${Protocol}_${Scenario}"
    $mock = $null

    $scriptPath = Join-Path `
        $PSScriptRoot "TestClientResponse.ps1"

    try {
        $mock = Start-TestProcess `
            -Executable "powershell.exe" `
            -Arguments @(
                "-NoProfile",
                "-ExecutionPolicy",
                "Bypass",
                "-File",
                ('"{0}"' -f $scriptPath),
                "-Protocol",
                $Protocol,
                "-Scenario",
                $Scenario
            ) `
            -LogName "${name}_Server"

        Start-Sleep -Seconds 2

        if ($mock.Process.HasExited) {
            throw "Mock server terminated before client startup."
        }

        $client = Get-ClientExecutable `
            -Protocol $Protocol

        $expectedExitCode = 3

        if ($Scenario -in @("FileInfo", "Segment")) {
            $expectedExitCode = 0
        }

        if ($Scenario -in @("FileInfo", "UnexpectedMessage")) {
            $arguments = @("info", "TestFile")
        }
        else {
            $arguments = @(
                "segment", "TestFile", "0", "8"
            )
        }

        $segmentPath = Join-Path `
            $script:DownloadsDirectory `
            "${Protocol}Client_TestFile_0_8.txt"

        if ($Scenario -eq "Segment") {
            if (Test-Path -LiteralPath $segmentPath) {
                Remove-Item -LiteralPath $segmentPath -Force
            }
        }

        $clientResult = Invoke-TestProcess `
            -Executable $client `
            -Arguments $arguments `
            -LogName "${name}_Client" `
            -TimeoutSeconds 45

        $mockHandle = $mock
        $mock = $null

        $mockResult = Wait-TestProcess `
            -Handle $mockHandle `
            -TimeoutSeconds 10

        $contentValid = $true

        if ($Scenario -eq "FileInfo") {
            $output = (
                $clientResult.Stdout + "`n" +
                $clientResult.Stderr
            )

            $contentValid = (
                ($output -match '(?im)^\s*File size:\s*8\s*$') -and
                ($output -match '9ac2197d9258257b1ae8463e4214e4cd0a578bc1517f2415928b91be4283fc48')
            )
        }

        if ($Scenario -eq "Segment") {
            $contentValid = $false

            if (Test-Path -LiteralPath $segmentPath) {
                $content = [System.IO.File]::ReadAllText(
                    $segmentPath
                )

                $contentValid = (
                    $content -ceq "ABCDEFGH"
                )
            }
        }

        $passed = (
            (-not $clientResult.TimedOut) -and
            ($null -ne $clientResult.ExitCode) -and
            ($clientResult.ExitCode -eq $expectedExitCode) -and
            (-not $mockResult.TimedOut) -and
            ($null -ne $mockResult.ExitCode) -and
            ($mockResult.ExitCode -eq 0) -and
            $contentValid
        )

        Add-TestResult `
            -Name $name `
            -Passed $passed `
            -Details (
                "Expected: $expectedExitCode; " +
                "Client: $($clientResult.ExitCode); " +
                "Mock: $($mockResult.ExitCode); " +
                "Content valid: $contentValid"
            )
    }
    finally {
        if ($null -ne $mock) {
            Stop-TestProcess -Handle $mock
        }

        Start-Sleep -Milliseconds 500
    }
}

# ========================================
# Regression suite
# ========================================

function Invoke-RegressionSuite {

    $unitTests = @(
        "CipherTests",
        "ProtocolTests",
        "FileManagerTests",
        "SegmentPlannerTests",
        "RateLimiterTests",
        "GlobalRateLimiterTests",
        "SegmentWriterTests"
    )

    foreach ($test in $unitTests) {
        Invoke-SuiteCase -Name $test -Action {
            Invoke-QtTest -Name $test
        }
    }

    Invoke-SuiteCase -Name "UnlimitedServerRegression" -Action {

        Invoke-WithServer `
            -Mode "unlimited" `
            -LogName "Regression_Unlimited_Server" `
            -Action {

                Invoke-QtTest `
                    -Name "DownloadManagerTests" `
                    -TimeoutSeconds 300

                Invoke-ScriptTest `
                    -Name "ServerProtocol" `
                    -ScriptName "TestServerProtocol.ps1"

                Invoke-ScriptTest `
                    -Name "ConcurrentProtocol" `
                    -ScriptName "TestConcurrentProtocol.ps1"

                Invoke-ScriptTest `
                    -Name "ConnectionLimit" `
                    -ScriptName "TestConnectionLimit.ps1"

                Invoke-ScriptTest `
                    -Name "RequestTimeout" `
                    -ScriptName "TestRequestTimeout.ps1"

                Invoke-ScriptTest `
                    -Name "ConcurrentTransfer" `
                    -ScriptName "TestConcurrentTransfer.ps1"

                foreach ($protocol in @("IPv4", "IPv6")) {

                    Invoke-ScriptTest `
                        -Name "StalledTransfer_$protocol" `
                        -ScriptName "TestStalledTransfer.ps1" `
                        -ScriptArguments @(
                            "-Protocol", $protocol
                        ) `
                        -TimeoutSeconds 90

                    Invoke-ScriptTest `
                        -Name "ClosingTimeout_$protocol" `
                        -ScriptName "TestClosingTimeout.ps1" `
                        -ScriptArguments @(
                            "-Protocol", $protocol
                        ) `
                        -TimeoutSeconds 90
                }
            }
    }

    Invoke-SuiteCase -Name "RecoveryRegression" -Action {

        Invoke-WithServer `
            -Mode "global" `
            -Rate 100 `
            -LogName "Regression_Recovery_Server" `
            -Action {

                foreach ($protocol in @("IPv4", "IPv6")) {

                    Invoke-ScriptTest `
                        -Name "AbruptDisconnect_$protocol" `
                        -ScriptName "TestAbruptDisconnect.ps1" `
                        -ScriptArguments @(
                            "-Protocol", $protocol
                        )

                    $result = Invoke-DownloadTest `
                        -Protocol $protocol `
                        -FileId "OneMiB" `
                        -Connections 4 `
                        -TimeoutSeconds 60 `
                        -LogName "Recovery_$protocol"

                    Add-TestResult `
                        -Name "Recovery_$protocol" `
                        -Passed $result.Passed `
                        -Details $result.Integrity.Details
                }
            }
    }

    $scenarios = @(
        "FileInfo",
        "Segment",
        "IncompleteSegment",
        "OversizedSegment",
        "InvalidCipher",
        "InvalidHeader",
        "UnexpectedMessage",
        "Disconnected"
    )

    foreach ($protocol in @("IPv4", "IPv6")) {

        foreach ($scenario in $scenarios) {

            Invoke-SuiteCase `
                -Name "Mock_${protocol}_${scenario}" `
                -Action {

                    Invoke-MockClientTest `
                        -Protocol $protocol `
                        -Scenario $scenario
                }
        }
    }

    Invoke-SuiteCase `
        -Name "CompleteDownloadFailures" `
        -Action {

            Invoke-ScriptTest `
                -Name "CompleteDownloadFailures" `
                -ScriptName "TestCompleteDownloadFailures.ps1" `
                -TimeoutSeconds 120
        }
}

# ========================================
# Integration suite
# ========================================

function Invoke-IntegrationSuite {

    Invoke-SuiteCase -Name "EndToEnd" -Action {

        Invoke-ScriptTest `
            -Name "EndToEnd" `
            -ScriptName "TestEndToEnd.ps1" `
            -TimeoutSeconds 600
    }

    Invoke-SuiteCase -Name "BoundaryCases" -Action {

        Invoke-ScriptTest `
            -Name "BoundaryCases" `
            -ScriptName "TestBoundaryCases.ps1" `
            -TimeoutSeconds 600
    }

    Invoke-SuiteCase -Name "MixedClients" -Action {

        Invoke-ScriptTest `
            -Name "MixedClients" `
            -ScriptName "TestMixedClients.ps1" `
            -TimeoutSeconds 600
    }

    Invoke-SuiteCase -Name "RateLimitIntegration" -Action {

        Invoke-ScriptTest `
            -Name "RateLimitIntegration" `
            -ScriptName "TestRateLimitIntegration.ps1" `
            -TimeoutSeconds 600
    }

    if (-not $SkipLongRun) {

        Invoke-SuiteCase -Name "LongRun" -Action {

            Invoke-ScriptTest `
                -Name "LongRun" `
                -ScriptName "TestLongRun.ps1" `
                -TimeoutSeconds 1800
        }
    }
    else {
        Write-Host "Long-run test explicitly skipped."
    }
}

# ========================================
# Main execution
# ========================================

Write-Host "========================================"
Write-Host "Fast Downloader - Automated Test Runner"
Write-Host "========================================"
Write-Host "Suite: $Suite"
Write-Host "Skip long run: $SkipLongRun"
Write-Host "Project root: $script:ProjectRoot"
Write-Host "Build directory: $script:BuildDirectory"
Write-Host "Log directory: $script:TestLogsDirectory"

try {
    if (
        (Test-ServerPort -Address "127.0.0.1") -or
        (Test-ServerPort -Address "::1")
    ) {
        throw "Port 27015 is already in use."
    }

    if ($Suite -in @("All", "Regression")) {
        Invoke-RegressionSuite
    }

    if ($Suite -in @("All", "Integration")) {
        Invoke-IntegrationSuite
    }
}
catch {
    Add-TestResult `
        -Name "TestRunner" `
        -Passed $false `
        -Details $_.Exception.Message
}
finally {
    $totalTimer.Stop()

    Write-TestSummary `
        -Title "Final automated test results"

    Export-TestResults `
        -Name "RunAllTests_$Suite"

    Write-Host ""
    Write-Host (
        "Total duration: {0:N2} seconds" -f
        $totalTimer.Elapsed.TotalSeconds
    )
}

if ($script:TestFailed -gt 0) {
    exit 1
}

exit 0