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
# Additional F9 test files

$testDirectory = Join-Path (Split-Path -Parent $PSScriptRoot) "TestFiles"

[System.IO.File]::WriteAllText(
    (Join-Path $testDirectory "Tiny.txt"),
    "AbZ",
    [System.Text.Encoding]::ASCII
)

$random = New-Object System.Random(12345)
$alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
$buffer = New-Object byte[] 1000003

for ($i = 0; $i -lt $buffer.Length; $i++) {
    $buffer[$i] = [byte][char]$alphabet[$random.Next(52)]
}

[System.IO.File]::WriteAllBytes(
    (Join-Path $testDirectory "RandomFile.txt"),
    $buffer
)

Write-Host "Generated Tiny.txt: 3 bytes"
Write-Host "Generated RandomFile.txt: 1000003 bytes"
# Additional F13 boundary test files

Write-Host ""
Write-Host "Generating F13 boundary test files"
Write-Host "===================================="

New-TestFile "SingleByte.txt" 1
New-TestFile "BlockMinusOne.txt" 4095
New-TestFile "ExactBlock.txt" 4096
New-TestFile "BlockPlusOne.txt" 4097
New-TestFile "TwoBlocks.txt" 8192
New-TestFile "TwoBlocksPlusOne.txt" 8193
New-TestFile "RateStress.txt" 131072

Write-Host ""
Write-Host "Final test file inventory"
Write-Host "===================================="

Get-ChildItem $directory -Filter "*.txt" |
    Sort-Object Name |
    ForEach-Object {
        $hash = Get-FileHash $_.FullName -Algorithm SHA256

        Write-Host "$($_.Name): $($_.Length) bytes"
        Write-Host "SHA-256: $($hash.Hash)"
    }

Write-Host ""
Write-Host "All F13 test files generated."