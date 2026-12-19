$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "TestHelpers.ps1")

Initialize-TestEnvironment
Reset-TestResults

$scenarios = @(
    @{
        Name = "MixedBasic"
        Clients = @(
            @{ Protocol = "IPv4"; FileId = "OneMiB"; Connections = 1 },
            @{ Protocol = "IPv6"; FileId = "OneMiB"; Connections = 1 }
        )
    },
    @{
        Name = "MixedParallel"
        Clients = @(
            @{ Protocol = "IPv4"; FileId = "FiveMiB"; Connections = 4 },
            @{ Protocol = "IPv6"; FileId = "FiveMiB"; Connections = 4 }
        )
    },
    @{
        Name = "IPv4Parallel"
        Clients = @(
            @{ Protocol = "IPv4"; FileId = "FiveMiB"; Connections = 8 },
            @{ Protocol = "IPv4"; FileId = "TenMiB"; Connections = 8 }
        )
    },
    @{
        Name = "IPv6Parallel"
        Clients = @(
            @{ Protocol = "IPv6"; FileId = "FiveMiB"; Connections = 8 },
            @{ Protocol = "IPv6"; FileId = "TenMiB"; Connections = 8 }
        )
    },
    @{
        Name = "MixedFourClients"
        Clients = @(
            @{ Protocol = "IPv4"; FileId = "FiveMiB"; Connections = 8 },
            @{ Protocol = "IPv4"; FileId = "TenMiB"; Connections = 8 },
            @{ Protocol = "IPv6"; FileId = "FiveMiB"; Connections = 8 },
            @{ Protocol = "IPv6"; FileId = "TenMiB"; Connections = 8 }
        )
    },
    @{
        Name = "MixedMaximum"
        Clients = @(
            @{ Protocol = "IPv4"; FileId = "FiveMiB"; Connections = 16 },
            @{ Protocol = "IPv4"; FileId = "TenMiB"; Connections = 16 },
            @{ Protocol = "IPv6"; FileId = "FiveMiB"; Connections = 16 },
            @{ Protocol = "IPv6"; FileId = "TenMiB"; Connections = 16 }
        )
    }
)

$server = $null

$script:VerifiedBytes = [long]0
$script:VerifiedClients = 0
$script:MixedClientResults = @()

$totalTimer = [System.Diagnostics.Stopwatch]::StartNew()

# ========================================
# Concurrent process observation
# ========================================

function Get-RunningClientCount {
    param(
        [array]$Tasks
    )

    $count = 0

    foreach ($task in $Tasks) {

        if (
            ($null -ne $task.Handle) -and
            (-not $task.Handle.Process.HasExited)
        ) {
            $count++
        }
    }

    return $count
}

function Get-EstablishedConnectionCount {

    $connections = @(
        Get-NetTCPConnection `
            -LocalPort $script:ServerPort `
            -State Established `
            -ErrorAction SilentlyContinue |
            Where-Object {
                $_.OwningProcess -eq $server.Process.Id
            }
    )

    return $connections.Count
}

# ========================================
# Mixed client scenario
# ========================================

function Invoke-MixedScenario {
    param(
        $Scenario
    )

    $name = $Scenario.Name

    $tasks = @()

    $peakClients = 0
    $peakConnections = 0

    $allClientsVerified = $true
    $scenarioTimedOut = $false

    $expectedClients = $Scenario.Clients.Count

    $expectedConnections = 0

    foreach ($client in $Scenario.Clients) {
        $expectedConnections += $client.Connections
    }

    $scenarioTimer = `
        [System.Diagnostics.Stopwatch]::StartNew()

    Write-Host ""
    Write-Host "========================================"
    Write-Host "Scenario: $name"
    Write-Host "========================================"
    Write-Host "Expected clients: $expectedClients"
    Write-Host "Requested connections: $expectedConnections"

    try {
        if ($server.Process.HasExited) {
            throw "Server terminated unexpectedly."
        }

        $initialCleanup = Test-TemporaryCleanup

        if (-not $initialCleanup.Passed) {
            throw "Temporary directories exist before scenario."
        }

        # Prepare all tasks before starting any client.

        $usedDestinations = @{}

        foreach ($client in $Scenario.Clients) {

            $source = Join-Path `
                $script:TestFilesDirectory `
                "$($client.FileId).txt"

            $destination = Get-DownloadPath `
                -Protocol $client.Protocol `
                -FileId $client.FileId

            if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
                throw "Source file not found: $source"
            }

            if ($usedDestinations.ContainsKey($destination)) {
                throw "Duplicate client output path: $destination"
            }

            $usedDestinations[$destination] = $true

            if (Test-Path -LiteralPath $destination) {
                Remove-Item -LiteralPath $destination -Force
            }

            $tasks += [PSCustomObject]@{
                Protocol = $client.Protocol
                FileId = $client.FileId
                Connections = $client.Connections
                Source = $source
                Destination = $destination
                Handle = $null
            }
        }

        # Start all clients without waiting for completion.

        foreach ($task in $tasks) {

            $executable = Get-ClientExecutable `
                -Protocol $task.Protocol

            $logName = (
                "Mixed_${name}_$($task.Protocol)_" +
                "$($task.FileId)"
            )

            $task.Handle = Start-TestProcess `
                -Executable $executable `
                -Arguments @(
                    "download",
                    $task.FileId,
                    "$($task.Connections)"
                ) `
                -LogName $logName
        }

        # Observe simultaneous client processes and TCP connections.

        $observationTimer = `
            [System.Diagnostics.Stopwatch]::StartNew()

        while ($true) {

            if ($server.Process.HasExited) {
                throw "Server terminated during concurrent downloads."
            }

            $runningClients = Get-RunningClientCount `
                -Tasks $tasks

            if ($runningClients -gt $peakClients) {
                $peakClients = $runningClients
            }

            if ($runningClients -eq 0) {
                break
            }

            $establishedConnections = `
                Get-EstablishedConnectionCount

            if ($establishedConnections -gt $peakConnections) {
                $peakConnections = $establishedConnections
            }

            if ($observationTimer.Elapsed.TotalSeconds -gt 90) {
                $scenarioTimedOut = $true
                break
            }

            Start-Sleep -Milliseconds 200
        }

        $observationTimer.Stop()

        if ($scenarioTimedOut) {
            throw "Concurrent download scenario timed out."
        }

        # Collect process results only after all clients have exited.

        foreach ($task in $tasks) {

            $handle = $task.Handle
            $task.Handle = $null

            $result = Wait-TestProcess `
                -Handle $handle `
                -TimeoutSeconds 5

            $integrity = Test-FileIntegrity `
                -Source $task.Source `
                -Destination $task.Destination

            $output = (
                $result.Stdout + "`n" +
                $result.Stderr
            )

            $completionValid = (
                $output -match '(?im)Download completed'
            )

            $clientPassed = (
                (-not $result.TimedOut) -and
                ($null -ne $result.ExitCode) -and
                ($result.ExitCode -eq 0) -and
                $integrity.Passed -and
                $completionValid
            )

            if ($clientPassed) {

                $script:VerifiedClients++

                $script:VerifiedBytes += [long](
                    Get-Item -LiteralPath $task.Source
                ).Length
            }
            else {
                $allClientsVerified = $false
            }

            $status = "FAIL"

            if ($clientPassed) {
                $status = "PASS"
            }

            $script:MixedClientResults += [PSCustomObject]@{
                Scenario = $name
                Protocol = $task.Protocol
                FileId = $task.FileId
                Connections = $task.Connections
                ExitCode = $result.ExitCode
                Integrity = $integrity.Passed
                Completion = $completionValid
                Status = $status
            }

            Write-Host (
                "[$status] $($task.Protocol) " +
                "$($task.FileId): " +
                "$($integrity.Details)"
            )
        }

        # Cleanup is checked after every client has finished.
        # Temporary directories belonging to active clients are valid.

        $cleanup = Test-TemporaryCleanup

        $clientOverlapValid = (
            $peakClients -eq $expectedClients
        )

        $connectionOverlapValid = (
            $peakConnections -eq $expectedConnections
        )

        $serverAlive = (
            -not $server.Process.HasExited
        )

        $passed = (
            $allClientsVerified -and
            $clientOverlapValid -and
            $connectionOverlapValid -and
            $cleanup.Passed -and
            $serverAlive
        )

        Write-Host ""
        Write-Host "Peak simultaneous clients: $peakClients"
        Write-Host "Peak TCP connections: $peakConnections"
        Write-Host "All client files verified: $allClientsVerified"
        Write-Host "Temporary cleanup: $($cleanup.Passed)"

        Add-TestResult `
            -Name $name `
            -Passed $passed `
            -Details (
                "Clients: $peakClients/$expectedClients; " +
                "TCP connections: " +
                "$peakConnections/$expectedConnections; " +
                "Integrity: $allClientsVerified; " +
                "Cleanup: $($cleanup.Passed); " +
                "Server alive: $serverAlive"
            )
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

        $scenarioTimer.Stop()

        Write-Host (
            "Scenario duration: {0:N2} seconds" -f
            $scenarioTimer.Elapsed.TotalSeconds
        )

        Start-Sleep -Milliseconds 500
    }
}

# ========================================
# Main execution
# ========================================

Write-Host "========================================"
Write-Host "Fast Downloader - Mixed Client Tests"
Write-Host "========================================"
Write-Host "Scenarios: $($scenarios.Count)"
Write-Host "Server mode: per-connection"
Write-Host "Rate limit: 100 KiB/s per connection"

try {
    if (-not (Get-Command Get-NetTCPConnection -ErrorAction SilentlyContinue)) {
        throw "Get-NetTCPConnection is unavailable."
    }

    $server = Start-TestServer `
        -Mode "per-connection" `
        -Rate 100 `
        -LogName "MixedClients_Server"

    foreach ($scenario in $scenarios) {

        Invoke-MixedScenario -Scenario $scenario

        if ($server.Process.HasExited) {
            throw "Server terminated unexpectedly."
        }
    }

    $finalCleanup = Test-TemporaryCleanup

    if (-not $finalCleanup.Passed) {
        throw "Temporary directories remain after testing."
    }
}
catch {
    Add-TestResult `
        -Name "MixedClientEnvironment" `
        -Passed $false `
        -Details $_.Exception.Message
}
finally {
    if ($null -ne $server) {
        Stop-TestServer -Handle $server
    }

    $totalTimer.Stop()

    Write-TestSummary `
        -Title "Mixed client test results"

    Export-TestResults `
        -Name "MixedClients"

    if ($script:MixedClientResults.Count -gt 0) {

        $path = Join-Path `
            $script:TestLogsDirectory `
            "MixedClientDetails.csv"

        $script:MixedClientResults |
            Export-Csv `
                -LiteralPath $path `
                -NoTypeInformation `
                -Encoding UTF8

        Write-Host "Client details saved to: $path"
    }

    Write-Host ""
    Write-Host "Verified clients: $script:VerifiedClients"
    Write-Host "Verified bytes: $script:VerifiedBytes"

    Write-Host (
        "Verified data: {0:N2} MiB" -f
        ($script:VerifiedBytes / 1MB)
    )

    Write-Host (
        "Total duration: {0:N2} seconds" -f
        $totalTimer.Elapsed.TotalSeconds
    )
}

if (
    ($script:TestFailed -gt 0) -or
    ($script:TestPassed -ne $scenarios.Count) -or
    ($script:VerifiedClients -ne 16)
) {
    exit 1
}

exit 0