$ErrorActionPreference = "Stop"

$projectRoot = Split-Path -Parent $PSScriptRoot

$downloadDirectory = Join-Path $projectRoot "Downloads"

$sourcePath = Join-Path $projectRoot "TestFiles\TenMiB.txt"

$sourceBytes = [System.IO.File]::ReadAllBytes($sourcePath)

$connectionCount = 16
$segmentLength = 655360

$processes = @()

$passed = 0
$failed = 0

$sha256 = [System.Security.Cryptography.SHA256]::Create()

$stopwatch = [System.Diagnostics.Stopwatch]::StartNew()

Write-Host "Starting $connectionCount client processes..."

for ($i = 0; $i -lt $connectionCount; $i++)
{
    if ($i % 2 -eq 0)
    {
        $clientName = "IPv4Client"
    }
    else
    {
        $clientName = "IPv6Client"
    }

    $offset = $i * $segmentLength

    $executable = Join-Path $projectRoot `
        "build\$clientName\release\$clientName.exe"

    $outputName = `
        "${clientName}_TenMiB_${offset}_${segmentLength}.txt"

    $outputPath = Join-Path `
        $downloadDirectory $outputName

    # Remove only the previous result of this test.
    if (Test-Path $outputPath)
    {
        Remove-Item -LiteralPath $outputPath -Force
    }

    $process = Start-Process `
        -FilePath $executable `
        -ArgumentList @(
            "segment",
            "TenMiB",
            "$offset",
            "$segmentLength"
        ) `
        -WindowStyle Hidden `
        -PassThru

    $processes += @{
        Process = $process
        Client = $clientName
        Offset = $offset
        Length = $segmentLength
        OutputPath = $outputPath
    }

    Write-Host "Started client $($i + 1): $clientName"
}

Write-Host ""
Write-Host "Waiting for clients..."

foreach ($entry in $processes)
{
    if (!$entry.Process.WaitForExit(60000))
    {
        $entry.Process.Kill()
        $entry.Process.WaitForExit()
    }
}

$stopwatch.Stop()

Write-Host ""
Write-Host "Verifying downloaded segments..."

foreach ($entry in $processes)
{
    try
    {
        if ($entry.Process.ExitCode -ne 0)
        {
            throw "Client exit code: $($entry.Process.ExitCode)"
        }

        if (!(Test-Path $entry.OutputPath))
        {
            throw "Output file does not exist"
        }

        $actualBytes = `
            [System.IO.File]::ReadAllBytes(
                $entry.OutputPath
            )

        if ($actualBytes.Length -ne $entry.Length)
        {
            throw "Incorrect segment size"
        }

        $expectedBytes = New-Object byte[] $entry.Length

        [System.Array]::Copy(
            $sourceBytes,
            $entry.Offset,
            $expectedBytes,
            0,
            $entry.Length
        )

        $expectedHash = `
            [System.BitConverter]::ToString(
                $sha256.ComputeHash($expectedBytes)
            )

        $actualHash = `
            [System.BitConverter]::ToString(
                $sha256.ComputeHash($actualBytes)
            )

        if ($expectedHash -ne $actualHash)
        {
            throw "SHA-256 mismatch"
        }

        Write-Host `
            "PASS: $($entry.Client), offset=$($entry.Offset), length=$($entry.Length)" `
            -ForegroundColor Green

        $passed++
    }
    catch
    {
        Write-Host `
            "FAIL: $($entry.Client), offset=$($entry.Offset): $_" `
            -ForegroundColor Red

        $failed++
    }
    finally
    {
        $entry.Process.Dispose()
    }
}

$sha256.Dispose()

Write-Host ""
Write-Host "================================"
Write-Host "Concurrent transfer test results"
Write-Host "IPv4 clients: 8"
Write-Host "IPv6 clients: 8"
Write-Host "Passed: $passed"
Write-Host "Failed: $failed"
Write-Host "Verified bytes: $($passed * $segmentLength)"
Write-Host "Elapsed seconds: $($stopwatch.Elapsed.TotalSeconds)"
Write-Host "================================"

if ($failed -gt 0)
{
    exit 1
}

exit 0