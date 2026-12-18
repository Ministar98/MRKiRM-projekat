$ErrorActionPreference = "Stop"

$projectRoot = Split-Path -Parent $PSScriptRoot

$sourceDirectory = Join-Path $projectRoot "TestFiles"
$downloadDirectory = Join-Path $projectRoot "Downloads"

$tests = @(
    @{
        Name = "IPv4 Small"
        Source = "Small.txt"
        Download = "IPv4Client_Small_0_52.txt"
        Offset = 0
        Length = 52
    },
    @{
        Name = "IPv6 TestFile segment"
        Source = "TestFile.txt"
        Download = "IPv6Client_TestFile_4096_8192.txt"
        Offset = 4096
        Length = 8192
    },
    @{
        Name = "IPv4 TestFile partial block"
        Source = "TestFile.txt"
        Download = "IPv4Client_TestFile_4096_10000.txt"
        Offset = 4096
        Length = 10000
    },
    @{
        Name = "IPv6 OneMiB"
        Source = "OneMiB.txt"
        Download = "IPv6Client_OneMiB_0_1048576.txt"
        Offset = 0
        Length = 1048576
    }
)

$passed = 0
$failed = 0

$sha256 = [System.Security.Cryptography.SHA256]::Create()

foreach ($test in $tests)
{
    Write-Host ""
    Write-Host "Test: $($test.Name)"

    try
    {
        $sourcePath = Join-Path `
            $sourceDirectory $test.Source

        $downloadPath = Join-Path `
            $downloadDirectory $test.Download

        $sourceBytes = `
            [System.IO.File]::ReadAllBytes($sourcePath)

        $actualBytes = `
            [System.IO.File]::ReadAllBytes($downloadPath)

        if ($actualBytes.Length -ne $test.Length)
        {
            throw "Incorrect downloaded file size"
        }

        $expectedBytes = New-Object byte[] $test.Length

        [System.Array]::Copy(
            $sourceBytes,
            $test.Offset,
            $expectedBytes,
            0,
            $test.Length
        )

        $equal = $true

        for ($i = 0; $i -lt $test.Length; $i++)
        {
            if ($expectedBytes[$i] -ne $actualBytes[$i])
            {
                $equal = $false

                Write-Host "Mismatch at byte: $i"

                break
            }
        }

        $expectedHash = (
            [System.BitConverter]::ToString(
                $sha256.ComputeHash($expectedBytes)
            )
        ).Replace("-", "").ToLowerInvariant()

        $actualHash = (
            [System.BitConverter]::ToString(
                $sha256.ComputeHash($actualBytes)
            )
        ).Replace("-", "").ToLowerInvariant()

        Write-Host "Offset: $($test.Offset)"
        Write-Host "Length: $($test.Length)"
        Write-Host "Expected SHA-256: $expectedHash"
        Write-Host "Actual SHA-256:   $actualHash"
        Write-Host "Byte-for-byte match: $equal"

        if (!$equal -or $expectedHash -ne $actualHash)
        {
            throw "Content integrity check failed"
        }

        Write-Host "PASS" -ForegroundColor Green

        $passed++
    }
    catch
    {
        Write-Host "FAIL: $_" -ForegroundColor Red

        $failed++
    }
}

$sha256.Dispose()

Write-Host ""
Write-Host "================================"
Write-Host "Segment integrity test results"
Write-Host "Passed: $passed"
Write-Host "Failed: $failed"
Write-Host "Total:  $($tests.Count)"
Write-Host "================================"

if ($failed -gt 0)
{
    exit 1
}

exit 0