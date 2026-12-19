$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "TestHelpers.ps1")

Initialize-TestEnvironment
Reset-TestResults

$protocols = @("IPv4", "IPv6")

$boundaryFiles = @(
    @{ Id = "Empty";            Size = 0 },
    @{ Id = "SingleByte";       Size = 1 },
    @{ Id = "Tiny";             Size = 3 },
    @{ Id = "BlockMinusOne";    Size = 4095 },
    @{ Id = "ExactBlock";       Size = 4096 },
    @{ Id = "BlockPlusOne";     Size = 4097 },
    @{ Id = "TwoBlocks";        Size = 8192 },
    @{ Id = "TwoBlocksPlusOne"; Size = 8193 }
)

$connectionCounts = @(1, 4, 16)

$segments = @(
    @{ Offset = 0;     Length = 1 },
    @{ Offset = 16383; Length = 1 },
    @{ Offset = 0;     Length = 4095 },
    @{ Offset = 0;     Length = 4096 },
    @{ Offset = 0;     Length = 4097 },
    @{ Offset = 4095;  Length = 2 },
    @{ Offset = 4096;  Length = 4096 },
    @{ Offset = 8192;  Length = 8192 },
    @{ Offset = 0;     Length = 16384 }
)

$negativeCases = @(
    @{
        Name = "OffsetOutsideFile"
        Arguments = @("segment", "TestFile", "16384", "1")
        ExpectedExitCode = 2
        ExpectedMessage = "Invalid segment"
    },
    @{
        Name = "SegmentOutsideFile"
        Arguments = @("segment", "TestFile", "16383", "2")
        ExpectedExitCode = 2
        ExpectedMessage = "Invalid segment"
    },
    @{
        Name = "ZeroLength"
        Arguments = @("segment", "TestFile", "0", "0")
        ExpectedExitCode = 1
        ExpectedMessage = "Invalid offset or segment length"
    },
    @{
        Name = "NegativeOffset"
        Arguments = @("segment", "TestFile", "-1", "1")
        ExpectedExitCode = 1
        ExpectedMessage = "Invalid offset or segment length"
    },
    @{
        Name = "NegativeLength"
        Arguments = @("segment", "TestFile", "0", "-1")
        ExpectedExitCode = 1
        ExpectedMessage = "Invalid offset or segment length"
    },
    @{
        Name = "OffsetOverflow"
        Arguments = @(
            "segment",
            "TestFile",
            "18446744073709551616",
            "1"
        )
        ExpectedExitCode = 1
        ExpectedMessage = "Invalid offset or segment length"
    },
    @{
        Name = "MissingFile"
        Arguments = @("download", "NonexistentTestFile", "4")
        ExpectedExitCode = 3
        ExpectedMessage = "Download failed: Metadata server error: 1"
    },
    @{
        Name = "InvalidFileContent"
        Arguments = @("download", "Invalid", "4")
        ExpectedExitCode = 3
        ExpectedMessage = "Download failed: Metadata server error: 4"
    },
    @{
        Name = "ZeroConnections"
        Arguments = @("download", "Small", "0")
        ExpectedExitCode = 1
        ExpectedMessage = "Invalid connection count"
    },
    @{
        Name = "TooManyConnections"
        Arguments = @("download", "Small", "17")
        ExpectedExitCode = 1
        ExpectedMessage = "Invalid connection count"
    },
    @{
        Name = "NegativeConnections"
        Arguments = @("download", "Small", "-1")
        ExpectedExitCode = 1
        ExpectedMessage = "Invalid connection count"
    },
    @{
        Name = "NonNumericConnections"
        Arguments = @("download", "Small", "abc")
        ExpectedExitCode = 1
        ExpectedMessage = "Invalid connection count"
    },
    @{
        Name = "InvalidFileId"
        Arguments = @("info", "Invalid123")
        ExpectedExitCode = 1
        ExpectedMessage = "Invalid file ID"
    }
)

$expectedScenarios = $protocols.Count * (
    ($boundaryFiles.Count * $connectionCounts.Count) +
    $segments.Count +
    $negativeCases.Count
)

$executedScenarios = 0
$server = $null

$totalTimer = [System.Diagnostics.Stopwatch]::StartNew()

# ========================================
# Boundary download tests
# ========================================

function Invoke-BoundaryDownload {
    param(
        [string]$Protocol,
        $File,
        [int]$Connections
    )

    $name = "Boundary_${Protocol}_$($File.Id)_$Connections"

    try {
        $result = Invoke-DownloadTest `
            -Protocol $Protocol `
            -FileId $File.Id `
            -Connections $Connections `
            -TimeoutSeconds 60 `
            -LogName $name

        $output = (
            $result.Output + "`n" +
            $result.ErrorOutput
        )

        $expectedSegments = [Math]::Min(
            [long]$File.Size,
            [long]$Connections
        )

        $segmentCountValid = $false

        if (
            $output -match
            '(?im)Active segment requests:\s*(\d+)'
        ) {
            $actualSegments = [int]$Matches[1]

            $segmentCountValid = (
                $actualSegments -eq $expectedSegments
            )
        }
        elseif ($File.Size -eq 0) {

            # Empty files may complete without starting
            # any segment requests.

            $segmentCountValid = $true
        }

        $completionValid = (
            $output -match '(?im)Download completed'
        )

        $passed = (
            $result.Passed -and
            $segmentCountValid -and
            $completionValid
        )

        Add-TestResult `
            -Name $name `
            -Passed $passed `
            -Details (
                "$($result.Integrity.Details); " +
                "Expected segments: $expectedSegments; " +
                "Segment count valid: $segmentCountValid; " +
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
# Boundary segment tests
# ========================================

function Invoke-BoundarySegment {
    param(
        [string]$Protocol,
        [long]$Offset,
        [long]$Length
    )

    $name = "Segment_${Protocol}_${Offset}_${Length}"

    $expectedPath = Join-Path `
        $script:TestLogsDirectory `
        "${name}_expected.bin"

    $destination = Join-Path `
        $script:DownloadsDirectory `
        "${Protocol}Client_TestFile_${Offset}_${Length}.txt"

    try {
        $source = Join-Path `
            $script:TestFilesDirectory "TestFile.txt"

        # Independently extract the expected segment.

        $sourceBytes = [System.IO.File]::ReadAllBytes(
            $source
        )

        $expectedBytes = New-Object byte[] ([int]$Length)

        [System.Array]::Copy(
            $sourceBytes,
            [int]$Offset,
            $expectedBytes,
            0,
            [int]$Length
        )

        [System.IO.File]::WriteAllBytes(
            $expectedPath,
            $expectedBytes
        )

        if (Test-Path -LiteralPath $destination) {
            Remove-Item -LiteralPath $destination -Force
        }

        $executable = Get-ClientExecutable `
            -Protocol $Protocol

        $result = Invoke-TestProcess `
            -Executable $executable `
            -Arguments @(
                "segment",
                "TestFile",
                "$Offset",
                "$Length"
            ) `
            -LogName $name `
            -TimeoutSeconds 30

        $integrity = Test-FileIntegrity `
            -Source $expectedPath `
            -Destination $destination

        $cleanup = Test-TemporaryCleanup

        $passed = (
            (-not $result.TimedOut) -and
            ($null -ne $result.ExitCode) -and
            ($result.ExitCode -eq 0) -and
            $integrity.Passed -and
            $cleanup.Passed
        )

        Add-TestResult `
            -Name $name `
            -Passed $passed `
            -Details (
                "Offset: $Offset; Length: $Length; " +
                "Exit code: $($result.ExitCode); " +
                "$($integrity.Details)"
            )
    }
    catch {
        Add-TestResult `
            -Name $name `
            -Passed $false `
            -Details $_.Exception.Message
    }
    finally {
        if (Test-Path -LiteralPath $expectedPath) {
            Remove-Item -LiteralPath $expectedPath -Force
        }
    }
}

# ========================================
# Invalid request tests
# ========================================

function Invoke-NegativeBoundaryCase {
    param(
        [string]$Protocol,
        $Case
    )

    $name = "Negative_${Protocol}_$($Case.Name)"

    try {
        $executable = Get-ClientExecutable `
            -Protocol $Protocol

        # Snapshot all existing download files.
        # Invalid requests must not create or modify output files.

        $before = @{}

        Get-ChildItem `
            -LiteralPath $script:DownloadsDirectory `
            -File `
            -Force |
            ForEach-Object {

                $before[$_.Name] = (
                    Get-FileHash `
                        -LiteralPath $_.FullName `
                        -Algorithm SHA256
                ).Hash
            }

        $result = Invoke-TestProcess `
            -Executable $executable `
            -Arguments $Case.Arguments `
            -LogName $name `
            -TimeoutSeconds 30

        $after = @{}

        Get-ChildItem `
            -LiteralPath $script:DownloadsDirectory `
            -File `
            -Force |
            ForEach-Object {

                $after[$_.Name] = (
                    Get-FileHash `
                        -LiteralPath $_.FullName `
                        -Algorithm SHA256
                ).Hash
            }

        $filesPreserved = (
            $before.Count -eq $after.Count
        )

        foreach ($fileName in $before.Keys) {

            if (
                (-not $after.ContainsKey($fileName)) -or
                ($before[$fileName] -ne $after[$fileName])
            ) {
                $filesPreserved = $false
                break
            }
        }

        $cleanup = Test-TemporaryCleanup

# Require the exact exit code for each scenario.

$exitValid = (
    ($null -ne $result.ExitCode) -and
    ($result.ExitCode -eq $Case.ExpectedExitCode)
)

$output = (
    $result.Stdout + "`n" +
    $result.Stderr
)

$messageValid = (
    $output -match (
        [regex]::Escape($Case.ExpectedMessage)
    )
)

$successReported = (
    $output -match (
        '(?im)Download completed|' +
        'Segment transfer completed|' +
        'File information received'
    )
)

$passed = (
    (-not $result.TimedOut) -and
    $exitValid -and
    $messageValid -and
    (-not $successReported) -and
    $filesPreserved -and
    $cleanup.Passed
)

Add-TestResult `
    -Name $name `
    -Passed $passed `
    -Details (
        "Exit code: $($result.ExitCode); " +
        "Expected exit code: $($Case.ExpectedExitCode); " +
        "Exit code valid: $exitValid; " +
        "Expected message: $($Case.ExpectedMessage); " +
        "Message valid: $messageValid; " +
        "Files preserved: $filesPreserved; " +
        "Cleanup: $($cleanup.Passed); " +
        "Success reported: $successReported"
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
# Main execution
# ========================================

Write-Host "========================================"
Write-Host "Fast Downloader - Boundary Tests"
Write-Host "========================================"
Write-Host "Expected scenarios: $expectedScenarios"

try {
    $initialCleanup = Test-TemporaryCleanup

    if (-not $initialCleanup.Passed) {
        throw "Temporary directories exist before testing."
    }

    foreach ($file in $boundaryFiles) {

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
            throw "Unexpected source size: $($file.Id)"
        }
    }

    $segmentSource = Join-Path `
        $script:TestFilesDirectory "TestFile.txt"

    if (
        (-not (Test-Path -LiteralPath $segmentSource -PathType Leaf)) -or
        ((Get-Item -LiteralPath $segmentSource).Length -ne 16384)
    ) {
        throw "Invalid segment source file."
    }

    $server = Start-TestServer `
        -Mode "unlimited" `
        -LogName "Boundary_Server"

    foreach ($protocol in $protocols) {

        Write-Host ""
        Write-Host "========================================"
        Write-Host "Protocol: $protocol"
        Write-Host "========================================"

        Write-Host ""
        Write-Host "Boundary file sizes"

        foreach ($file in $boundaryFiles) {

            foreach ($connections in $connectionCounts) {

                if ($server.Process.HasExited) {
                    throw "Server terminated unexpectedly."
                }

                $executedScenarios++

                Invoke-BoundaryDownload `
                    -Protocol $protocol `
                    -File $file `
                    -Connections $connections
            }
        }

        Write-Host ""
        Write-Host "Boundary segment ranges"

        foreach ($segment in $segments) {

            if ($server.Process.HasExited) {
                throw "Server terminated unexpectedly."
            }

            $executedScenarios++

            Invoke-BoundarySegment `
                -Protocol $protocol `
                -Offset $segment.Offset `
                -Length $segment.Length
        }

        Write-Host ""
        Write-Host "Invalid requests"

        foreach ($case in $negativeCases) {

            if ($server.Process.HasExited) {
                throw "Server terminated unexpectedly."
            }

            $executedScenarios++

            Invoke-NegativeBoundaryCase `
                -Protocol $protocol `
                -Case $case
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
        -Name "BoundaryTestEnvironment" `
        -Passed $false `
        -Details $_.Exception.Message
}
finally {
    if ($null -ne $server) {
        Stop-TestServer -Handle $server
    }

    $totalTimer.Stop()

    Write-TestSummary `
        -Title "Boundary test results"

    Export-TestResults `
        -Name "BoundaryCases"

    Write-Host ""
    Write-Host "Expected scenarios: $expectedScenarios"
    Write-Host "Executed scenarios: $executedScenarios"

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