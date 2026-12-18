 $ErrorActionPreference = "Stop"

$projectRoot = Split-Path -Parent $PSScriptRoot
$directory = Join-Path $projectRoot "TestFiles"

[System.IO.Directory]::CreateDirectory($directory) | Out-Null

$alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"

function New-TestFile {
    param(
        [string]$Name,
        [int]$Size
    )

    $path = Join-Path $directory $Name

    $repetitions = [int][Math]::Ceiling(
        $Size / [double]$alphabet.Length
    )

    $content = ($alphabet * $repetitions).Substring(
        0, $Size
    )

    [System.IO.File]::WriteAllText(
        $path,
        $content,
        [System.Text.Encoding]::ASCII
    )

    $file = Get-Item $path

    Write-Host "$($file.Name): $($file.Length) bytes"
}

Write-Host "Generating FastDownloader test files"
Write-Host "===================================="

New-TestFile "Small.txt" 52
New-TestFile "TestFile.txt" 16384
New-TestFile "OneMiB.txt" 1048576
New-TestFile "FiveMiB.txt" 5242880
New-TestFile "TenMiB.txt" 10485760
New-TestFile "Empty.txt" 0

[System.IO.File]::WriteAllText(
    (Join-Path $directory "Invalid.txt"),
    "ABC123XYZ",
    [System.Text.Encoding]::ASCII
)

Write-Host "Invalid.txt: 9 bytes"

Write-Host ""
Write-Host "SHA-256 hashes"
Write-Host "===================================="

Get-ChildItem $directory -Filter "*.txt" |
    ForEach-Object {
        $hash = Get-FileHash $_.FullName -Algorithm SHA256
        Write-Host "$($_.Name): $($hash.Hash)"
    }

Write-Host ""
Write-Host "Test file generation completed."