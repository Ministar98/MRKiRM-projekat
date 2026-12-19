$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "TestHelpers.ps1")

Initialize-TestEnvironment
Reset-TestResults

$scenarios = @(
    @{
        Name = "Interrupted"
        ExpectedMessage = "Server disconnected before request completion"
    },
    @{
        Name = "WrongHash"
        ExpectedMessage = "SHA-256 verification failed"
    },
    @{
        Name = "InsufficientDiskSpace"
        ExpectedMessage = "Insufficient disk space"
    }
)

$mockScript = Join-Path `
    $PSScriptRoot "TestDownloadFailure.ps1"

$source = Join-Path `
    $script:TestFilesDirectory "OneMiB.txt"

$output = Get-DownloadPath `
    -Protocol "IPv4" `
    -FileId "OneMiB"

$backupPath = $null
$fixtureCreated = $false

Write-Host "========================================"
Write-Host "Complete download failure tests"
Write-Host "========================================"

try {
    if (
        (Test-ServerPort -Address "127.0.0.1") -or
        (Test-ServerPort -Address "::1")
    ) {
        throw "Port 27015 is already in use."
    }

    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
        throw "Required test file not found: $source"
    }

    if (-not (Test-Path -LiteralPath $mockScript -PathType Leaf)) {
        throw "Mock server script not found: $mockScript"
    }

    $initialCleanup = Test-TemporaryCleanup

    if (-not $initialCleanup.Passed) {
        throw "Temporary directories exist before testing."
    }

    # Preserve any output file that existed before testing.

    if (Test-Path -LiteralPath $output) {

        if (-not (Test-Path -LiteralPath $output -PathType Leaf)) {
            throw "Output path is not a regular file."
        }

        $backupName = "failure_test_backup_{0}.bak" -f `
            [Guid]::NewGuid().ToString("N")

        $backupPath = Join-Path `
            $script:TestLogsDirectory $backupName

        Copy-Item `
            -LiteralPath $output `
            -Destination $backupPath
    }

    # Prepare a known valid destination file.

    $fixtureCreated = $true

    Copy-Item `
        -LiteralPath $source `
        -Destination $output `
        -Force

    $originalHash = (
        Get-FileHash `
            -LiteralPath $output `
            -Algorithm SHA256
    ).Hash

    $originalSize = (
        Get-Item -LiteralPath $output
    ).Length

    foreach ($scenario in $scenarios) {

        $name = $scenario.Name
        $mock = $null

        Write-Host ""
        Write-Host "========================================"
        Write-Host "Scenario: $name"
        Write-Host "========================================"

        try {
            # Restore the known fixture before each scenario.

            Copy-Item `
                -LiteralPath $source `
                -Destination $output `
                -Force

            $mock = Start-TestProcess `
                -Executable "powershell.exe" `
                -Arguments @(
                    "-NoProfile",
                    "-ExecutionPolicy",
                    "Bypass",
                    "-File",
                    ('"{0}"' -f $mockScript),
                    "-Scenario",
                    $name
                ) `
                -LogName "Failure_${name}_Server"

            # Do not probe the mock server with a TCP connection.
            # Such a connection could consume its expected request.

            Start-Sleep -Seconds 2

            if ($mock.Process.HasExited) {
                throw "Mock server terminated before client startup."
            }

            $clientResult = Invoke-TestProcess `
                -Executable $script:IPv4Executable `
                -Arguments @(
                    "download",
                    "OneMiB",
                    "1"
                ) `
                -LogName "Failure_${name}_Client" `
                -TimeoutSeconds 45

            $mockHandle = $mock
            $mock = $null

            $mockResult = Wait-TestProcess `
                -Handle $mockHandle `
                -TimeoutSeconds 15

            $clientOutput = (
                $clientResult.Stdout + "`n" +
                $clientResult.Stderr
            )

            $mockOutput = (
                $mockResult.Stdout + "`n" +
                $mockResult.Stderr
            )

            $clientExitValid = (
                (-not $clientResult.TimedOut) -and
                ($null -ne $clientResult.ExitCode) -and
                ($clientResult.ExitCode -eq 3)
            )

            $mockExitValid = (
                (-not $mockResult.TimedOut) -and
                ($null -ne $mockResult.ExitCode) -and
                ($mockResult.ExitCode -eq 0)
            )

            $messageValid = (
                $clientOutput -match
                [Regex]::Escape($scenario.ExpectedMessage)
            )

            $mockBehaviorValid = $false

            switch ($name) {

                "Interrupted" {
                    $mockBehaviorValid = (
                        $mockOutput -match
                        "Simulating interrupted transfer"
                    )
                }

                "WrongHash" {
                    $mockBehaviorValid = (
                        $mockOutput -match
                        "Complete segment sent"
                    )
                }

                "InsufficientDiskSpace" {
                    $mockBehaviorValid = (
                        $mockOutput -match
                        "PASS: No segment connections established"
                    )
                }
            }

            $preserved = $false

            if (Test-Path -LiteralPath $output -PathType Leaf) {

                $currentHash = (
                    Get-FileHash `
                        -LiteralPath $output `
                        -Algorithm SHA256
                ).Hash

                $currentSize = (
                    Get-Item -LiteralPath $output
                ).Length

                $preserved = (
                    ($currentHash -eq $originalHash) -and
                    ($currentSize -eq $originalSize)
                )
            }

            $cleanup = Test-TemporaryCleanup

            $passed = (
                $clientExitValid -and
                $mockExitValid -and
                $messageValid -and
                $mockBehaviorValid -and
                $preserved -and
                $cleanup.Passed
            )

            Write-Host ""
            Write-Host "Client output:"
            Write-Host $clientOutput

            Write-Host ""
            Write-Host "Mock server output:"
            Write-Host $mockOutput

            Write-Host ""
            Write-Host "Expected client exit code: 3"
            Write-Host "Actual client exit code: $($clientResult.ExitCode)"
            Write-Host "Mock server exit code: $($mockResult.ExitCode)"
            Write-Host "Expected error detected: $messageValid"
            Write-Host "Mock behavior valid: $mockBehaviorValid"
            Write-Host "Original file preserved: $preserved"
            Write-Host "Temporary directories: $($cleanup.Count)"

            Add-TestResult `
                -Name $name `
                -Passed $passed `
                -Details (
                    "Client exit valid: $clientExitValid; " +
                    "Mock exit valid: $mockExitValid; " +
                    "Error message valid: $messageValid; " +
                    "Mock behavior valid: $mockBehaviorValid; " +
                    "File preserved: $preserved; " +
                    "Cleanup: $($cleanup.Passed)"
                )
        }
        catch {
            Add-TestResult `
                -Name $name `
                -Passed $false `
                -Details $_.Exception.Message
        }
        finally {
            if ($null -ne $mock) {
                Stop-TestProcess -Handle $mock
            }

            Start-Sleep -Milliseconds 500
        }
    }
}
catch {
    Add-TestResult `
        -Name "FailureTestEnvironment" `
        -Passed $false `
        -Details $_.Exception.Message
}
finally {

    # Restore the state that existed before testing.

    try {
        if ($fixtureCreated) {

            if ($null -ne $backupPath) {

                Copy-Item `
                    -LiteralPath $backupPath `
                    -Destination $output `
                    -Force

                $restoration = Test-FileIntegrity `
                    -Source $backupPath `
                    -Destination $output

                if (-not $restoration.Passed) {
                    throw "Original output restoration failed."
                }

                Remove-Item `
                    -LiteralPath $backupPath `
                    -Force

                Write-Host "Original output file restored."
            }
            elseif (Test-Path -LiteralPath $output) {

                Remove-Item `
                    -LiteralPath $output `
                    -Force

                Write-Host "Temporary test output removed."
            }
        }
    }
    catch {
        Add-TestResult `
            -Name "OutputRestoration" `
            -Passed $false `
            -Details $_.Exception.Message

        if ($null -ne $backupPath) {
            Write-Host "Backup retained at: $backupPath"
        }
    }

    Write-TestSummary `
        -Title "Complete download failure test results"

    Export-TestResults `
        -Name "CompleteDownloadFailures"
}

if ($script:TestFailed -gt 0) {
    exit 1
}

exit 0