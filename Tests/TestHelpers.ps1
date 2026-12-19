$ErrorActionPreference = "Stop"

# Project paths

$script:ProjectRoot = Split-Path -Parent $PSScriptRoot
$script:BuildDirectory = Join-Path $script:ProjectRoot "build"
$script:TestFilesDirectory = Join-Path $script:ProjectRoot "TestFiles"
$script:DownloadsDirectory = Join-Path $script:ProjectRoot "Downloads"
$script:TestLogsDirectory = Join-Path $script:BuildDirectory "TestLogs"

$script:ServerExecutable = Join-Path `
    $script:BuildDirectory "Server\release\Server.exe"

$script:IPv4Executable = Join-Path `
    $script:BuildDirectory "IPv4Client\release\IPv4Client.exe"

$script:IPv6Executable = Join-Path `
    $script:BuildDirectory "IPv6Client\release\IPv6Client.exe"

$script:ServerPort = 27015

$script:TestPassed = 0
$script:TestFailed = 0
$script:TestResults = @()

# Test environment

function Initialize-TestEnvironment {
    foreach ($directory in @(
        $script:DownloadsDirectory,
        $script:TestLogsDirectory
    )) {
        [System.IO.Directory]::CreateDirectory(
            $directory
        ) | Out-Null
    }

    foreach ($executable in @(
        $script:ServerExecutable,
        $script:IPv4Executable,
        $script:IPv6Executable
    )) {
        if (-not (Test-Path -LiteralPath $executable -PathType Leaf)) {
            throw "Executable not found: $executable"
        }
    }

    if (-not (Test-Path $script:TestFilesDirectory -PathType Container)) {
        throw "TestFiles directory not found."
    }
}

# Test result management

function Reset-TestResults {
    $script:TestPassed = 0
    $script:TestFailed = 0
    $script:TestResults = @()
}

function Add-TestResult {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Name,

        [Parameter(Mandatory = $true)]
        [bool]$Passed,

        [string]$Details = ""
    )

    if ($Passed) {
        $script:TestPassed++
        $status = "PASS"
        $color = "Green"
    }
    else {
        $script:TestFailed++
        $status = "FAIL"
        $color = "Red"
    }

    $script:TestResults += [PSCustomObject]@{
        Name = $Name
        Status = $status
        Details = $Details
    }

    Write-Host "[$status] $Name" -ForegroundColor $color

    if ($Details) {
        Write-Host "       $Details"
    }
}

function Write-TestSummary {
    param(
        [string]$Title = "Test results"
    )

    $total = $script:TestPassed + $script:TestFailed

    Write-Host ""
    Write-Host "========================================"
    Write-Host $Title
    Write-Host "========================================"
    Write-Host "Total:  $total"
    Write-Host "Passed: $script:TestPassed"
    Write-Host "Failed: $script:TestFailed"
    Write-Host "========================================"

    if ($script:TestFailed -gt 0) {
        Write-Host ""
        Write-Host "Failed scenarios:" -ForegroundColor Red

        $script:TestResults |
            Where-Object { $_.Status -eq "FAIL" } |
            Format-Table Name, Details -AutoSize |
            Out-Host
    }
}

function Export-TestResults {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Name
    )

    $path = Join-Path $script:TestLogsDirectory "$Name.csv"

    $script:TestResults |
        Export-Csv -LiteralPath $path `
            -NoTypeInformation `
            -Encoding UTF8

    Write-Host "Results saved to: $path"
}

# Client selection

function Get-ClientExecutable {
    param(
        [Parameter(Mandatory = $true)]
        [ValidateSet("IPv4", "IPv6")]
        [string]$Protocol
    )

    if ($Protocol -eq "IPv4") {
        return $script:IPv4Executable
    }

    return $script:IPv6Executable
}

function Get-DownloadPath {
    param(
        [Parameter(Mandatory = $true)]
        [ValidateSet("IPv4", "IPv6")]
        [string]$Protocol,

        [Parameter(Mandatory = $true)]
        [string]$FileId
    )

    $name = "${Protocol}Client_${FileId}.txt"

    return (Join-Path $script:DownloadsDirectory $name)
}

# Process management

function Start-TestProcess {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Executable,

        [string[]]$Arguments = @(),

        [Parameter(Mandatory = $true)]
        [string]$LogName,

        [string]$WorkingDirectory = $script:BuildDirectory
    )

    $stdout = Join-Path `
        $script:TestLogsDirectory "${LogName}_stdout.log"

    $stderr = Join-Path `
        $script:TestLogsDirectory "${LogName}_stderr.log"

    $parameters = @{
        FilePath = $Executable
        WorkingDirectory = $WorkingDirectory
        RedirectStandardOutput = $stdout
        RedirectStandardError = $stderr
        PassThru = $true
        WindowStyle = "Hidden"
    }

    if ($Arguments.Count -gt 0) {
        $parameters.ArgumentList = $Arguments
    }

    $stopwatch = [System.Diagnostics.Stopwatch]::StartNew()

    $process = Start-Process @parameters

    # Retain the process handle before the process exits.
    # This prevents unavailable exit codes in Windows PowerShell.

    try {
        $null = $process.Handle
    }
    catch {
    try {
        Stop-TestProcessTree -Process $process
    }
    finally {
        $stopwatch.Stop()
        $process.Dispose()
    }

    throw
}

    return [PSCustomObject]@{
        Process = $process
        Stopwatch = $stopwatch
        StdoutPath = $stdout
        StderrPath = $stderr
        LogName = $LogName
    }
}

function Stop-TestProcessTree {
    param(
        [Parameter(Mandatory = $true)]
        [System.Diagnostics.Process]$Process
    )

    if ($Process.HasExited) {
        return
    }

    $processId = $Process.Id

    & taskkill.exe /PID $processId /T /F 2>&1 |
        Out-Null

    if (-not $Process.WaitForExit(5000)) {

        if (-not $Process.HasExited) {
            $Process.Kill()
        }

        if (-not $Process.WaitForExit(5000)) {
            throw "Unable to terminate process $processId."
        }
    }
}

function Stop-TestProcess {
    param(
        [Parameter(Mandatory = $true)]
        $Handle
    )

    try {
        if (-not $Handle.Process.HasExited) {
            $Handle.Process.Kill()
            $Handle.Process.WaitForExit()
        }
    }
    finally {
        $Handle.Stopwatch.Stop()
        $Handle.Process.Dispose()
    }
}

function Wait-TestProcess {
    param(
        [Parameter(Mandatory = $true)]
        $Handle,

        [ValidateRange(1, 86400)]
        [int]$TimeoutSeconds = 60
    )

    $timedOut = $false
    $exitCode = $null
    $elapsedSeconds = 0.0

    try {
        $finished = $Handle.Process.WaitForExit(
            $TimeoutSeconds * 1000
        )

        if (-not $finished) {

            $timedOut = $true

            Stop-TestProcessTree `
                -Process $Handle.Process
        }

        $Handle.Process.WaitForExit()
        $Handle.Stopwatch.Stop()

        if (-not $timedOut) {
            $exitCode = $Handle.Process.ExitCode
        }

        # Measure actual process lifetime instead of
        # the time at which the result was collected.

        try {
            $startTime = $Handle.Process.StartTime
            $exitTime = $Handle.Process.ExitTime

            $elapsedSeconds = (
                $exitTime - $startTime
            ).TotalSeconds

            if ($elapsedSeconds -le 0) {
                throw "Invalid process lifetime."
            }
        }
        catch {
            $elapsedSeconds = (
                $Handle.Stopwatch.Elapsed.TotalSeconds
            )

            Write-Warning (
                "Process lifetime unavailable for " +
                "$($Handle.LogName). Using stopwatch."
            )
        }

        $stdout = ""

        if (Test-Path -LiteralPath $Handle.StdoutPath) {
            $stdout = [string](
                Get-Content `
                    -LiteralPath $Handle.StdoutPath `
                    -Raw
            )
        }

        $stderr = ""

        if (Test-Path -LiteralPath $Handle.StderrPath) {
            $stderr = [string](
                Get-Content `
                    -LiteralPath $Handle.StderrPath `
                    -Raw
            )
        }

        return [PSCustomObject]@{
            ExitCode = $exitCode
            TimedOut = $timedOut
            ElapsedSeconds = $elapsedSeconds
            Stdout = $stdout
            Stderr = $stderr
            StdoutPath = $Handle.StdoutPath
            StderrPath = $Handle.StderrPath
        }
    }
    finally {
        try {
            Stop-TestProcessTree `
                -Process $Handle.Process
        }
        finally {
            $Handle.Stopwatch.Stop()
            $Handle.Process.Dispose()
        }
    }
}

function Invoke-TestProcess {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Executable,

        [string[]]$Arguments = @(),

        [Parameter(Mandatory = $true)]
        [string]$LogName,

        [int]$TimeoutSeconds = 60
    )

    $handle = Start-TestProcess `
        -Executable $Executable `
        -Arguments $Arguments `
        -LogName $LogName

    return (Wait-TestProcess `
        -Handle $handle `
        -TimeoutSeconds $TimeoutSeconds)
}

# Server management

function Test-ServerPort {
    param(
        [string]$Address = "127.0.0.1",

        [int]$Port = $script:ServerPort,

        [int]$TimeoutMilliseconds = 500
    )

    $addressObject = [System.Net.IPAddress]::Parse($Address)

    $client = New-Object System.Net.Sockets.TcpClient(
        $addressObject.AddressFamily
    )

    try {
        $task = $client.ConnectAsync(
            $addressObject,
            $Port
        )

        if (-not $task.Wait($TimeoutMilliseconds)) {
            return $false
        }

        return $client.Connected
    }
    catch {
        return $false
    }
    finally {
        $client.Close()
    }
}

function Start-TestServer {
    param(
        [ValidateSet("unlimited", "per-connection", "global")]
        [string]$Mode = "unlimited",

        [ValidateRange(4, 1024)]
        [int]$Rate = 100,

        [string]$LogName = "Server"
    )

    if (
        (Test-ServerPort -Address "127.0.0.1") -or
        (Test-ServerPort -Address "::1")
    ) {
        throw "Server port $script:ServerPort is already in use."
    }

    $arguments = @(
        "--root",
        ('"{0}"' -f $script:TestFilesDirectory),
        "--mode",
        $Mode
    )

    if ($Mode -ne "unlimited") {
        $arguments += @(
            "--rate",
            "$Rate"
        )
    }

    $handle = Start-TestProcess `
        -Executable $script:ServerExecutable `
        -Arguments $arguments `
        -LogName $LogName

    try {
        $ready = $false

        for ($attempt = 0; $attempt -lt 40; $attempt++) {

            if ($handle.Process.HasExited) {
                throw "Server terminated during startup."
            }

            $ipv4Ready = Test-ServerPort -Address "127.0.0.1"
            $ipv6Ready = Test-ServerPort -Address "::1"

            if ($ipv4Ready -and $ipv6Ready) {
                $ready = $true
                break
            }

            Start-Sleep -Milliseconds 250
        }

        if (-not $ready) {
            throw "Dual-stack server startup timeout."
        }

        Write-Host "Server started: $Mode"

        if ($Mode -ne "unlimited") {
            Write-Host "Rate limit: $Rate KiB/s"
        }

        return $handle
    }
    catch {
        Stop-TestProcess -Handle $handle
        throw
    }
}

function Stop-TestServer {
    param(
        [Parameter(Mandatory = $true)]
        $Handle
    )

    Stop-TestProcess -Handle $Handle

    Write-Host "Test server stopped."
}

# File integrity

function Test-FileIntegrity {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Source,

        [Parameter(Mandatory = $true)]
        [string]$Destination
    )

    if (-not (Test-Path -LiteralPath $Source -PathType Leaf)) {
        return [PSCustomObject]@{
            Passed = $false
            Details = "Source file not found."
        }
    }

    if (-not (Test-Path -LiteralPath $Destination -PathType Leaf)) {
        return [PSCustomObject]@{
            Passed = $false
            Details = "Destination file not found."
        }
    }

    $sourceSize = (Get-Item -LiteralPath $Source).Length

    $destinationSize = (
        Get-Item -LiteralPath $Destination
    ).Length

    if ($sourceSize -ne $destinationSize) {
        return [PSCustomObject]@{
            Passed = $false
            Details = "File size mismatch: $sourceSize / $destinationSize"
        }
    }

    $sourceHash = (
        Get-FileHash -LiteralPath $Source -Algorithm SHA256
    ).Hash

    $destinationHash = (
        Get-FileHash -LiteralPath $Destination -Algorithm SHA256
    ).Hash

    $passed = ($sourceHash -eq $destinationHash)

    return [PSCustomObject]@{
        Passed = $passed
        Details = "Size: $destinationSize bytes; SHA-256 match: $passed"
        SourceHash = $sourceHash
        DestinationHash = $destinationHash
        Size = $destinationSize
    }
}

# Temporary directory verification

function Test-TemporaryCleanup {
    $directories = @(
        Get-ChildItem `
            -LiteralPath $script:DownloadsDirectory `
            -Directory `
            -Force `
            -Filter "fastdownloader-*"
    )

    return [PSCustomObject]@{
        Passed = ($directories.Count -eq 0)
        Count = $directories.Count
        Details = "Remaining temporary directories: $($directories.Count)"
    }
}

# Complete download execution

function Invoke-DownloadTest {
    param(
        [Parameter(Mandatory = $true)]
        [ValidateSet("IPv4", "IPv6")]
        [string]$Protocol,

        [Parameter(Mandatory = $true)]
        [string]$FileId,

        [ValidateRange(1, 16)]
        [int]$Connections = 1,

        [int]$TimeoutSeconds = 60,

        [string]$LogName = ""
    )

    if (-not $LogName) {
        $LogName = "${Protocol}_${FileId}_${Connections}"
    }

    $source = Join-Path `
        $script:TestFilesDirectory "$FileId.txt"

    $destination = Get-DownloadPath `
        -Protocol $Protocol `
        -FileId $FileId

    # Remove old output to prevent a false positive
    # caused by a file from an earlier successful test.

    if (Test-Path -LiteralPath $destination) {
        Remove-Item -LiteralPath $destination -Force
    }

    $executable = Get-ClientExecutable -Protocol $Protocol

    $result = Invoke-TestProcess `
        -Executable $executable `
        -Arguments @(
            "download",
            $FileId,
            "$Connections"
        ) `
        -LogName $LogName `
        -TimeoutSeconds $TimeoutSeconds

    $integrity = Test-FileIntegrity `
        -Source $source `
        -Destination $destination

    $cleanup = Test-TemporaryCleanup

    $passed = (
        (-not $result.TimedOut) -and
        ($null -ne $result.ExitCode) -and
        ($result.ExitCode -eq 0) -and
        $integrity.Passed -and
        $cleanup.Passed
    )

    return [PSCustomObject]@{
        Passed = $passed
        Protocol = $Protocol
        FileId = $FileId
        Connections = $Connections
        ExitCode = $result.ExitCode
        TimedOut = $result.TimedOut
        ElapsedSeconds = $result.ElapsedSeconds
        Integrity = $integrity
        Cleanup = $cleanup
        Output = $result.Stdout
        ErrorOutput = $result.Stderr
        OutputPath = $destination
        StdoutPath = $result.StdoutPath
        StderrPath = $result.StderrPath
    }
}