$ErrorActionPreference = "Stop"

$script:Passed = 0
$script:Failed = 0

$projectRoot = Split-Path -Parent $PSScriptRoot

$sourcePath = Join-Path $projectRoot "TestFiles\TestFile.txt"

$sourceBytes = [System.IO.File]::ReadAllBytes($sourcePath)

$alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"

function Encrypt-Text
{
    param([string]$Text)

    $result = New-Object byte[] $Text.Length

    for ($i = 0; $i -lt $Text.Length; $i++)
    {
        $index = $alphabet.IndexOf($Text[$i])

        if ($index -lt 0)
        {
            throw "Invalid plaintext character"
        }

        $randomIndex = Get-Random -Minimum 0 -Maximum 3

        $result[$i] = [byte](
            $index + 1 + 52 * $randomIndex
        )
    }

    return ,$result
}

function Decrypt-Data
{
    param([byte[]]$Data)

    $result = New-Object byte[] $Data.Length

    for ($i = 0; $i -lt $Data.Length; $i++)
    {
        $code = [int]$Data[$i]

        if ($code -lt 1 -or $code -gt 156)
        {
            throw "Invalid homophonic code: $code"
        }

        $index = ($code - 1) % 52

        $result[$i] = [byte][char]$alphabet[$index]
    }

    return ,$result
}

function Get-BigEndian64
{
    param([UInt64]$Value)

    $bytes = [BitConverter]::GetBytes($Value)

    if ([BitConverter]::IsLittleEndian)
    {
        [Array]::Reverse($bytes)
    }

    return ,$bytes
}

function New-Frame
{
    param(
        [byte]$Type,
        [byte[]]$Payload
    )

    $length = [BitConverter]::GetBytes(
        [UInt32]$Payload.Length
    )

    if ([BitConverter]::IsLittleEndian)
    {
        [Array]::Reverse($length)
    }

    return ,([byte[]](
        @($Type) + $length + $Payload
    ))
}

function Read-Exact
{
    param(
        $Stream,
        [int]$Length
    )

    $buffer = New-Object byte[] $Length
    $received = 0

    while ($received -lt $Length)
    {
        $count = $Stream.Read(
            $buffer,
            $received,
            $Length - $received
        )

        if ($count -eq 0)
        {
            throw "Unexpected connection closure"
        }

        $received += $count
    }

    return ,$buffer
}

function Read-Frame
{
    param($Stream)

    $header = Read-Exact -Stream $Stream -Length 5

    $type = $header[0]

    $lengthBytes = [byte[]]($header[1..4])

    if ([BitConverter]::IsLittleEndian)
    {
        [Array]::Reverse($lengthBytes)
    }

    $length = [BitConverter]::ToUInt32(
        $lengthBytes, 0
    )

    if ($length -gt 4096)
    {
        throw "Invalid response payload length"
    }

    $payload = Read-Exact `
        -Stream $Stream `
        -Length ([int]$length)

    return @{
        Type = $type
        Length = $length
        Payload = $payload
    }
}

function Get-Sha256
{
    param([byte[]]$Data)

    $sha = [System.Security.Cryptography.SHA256]::Create()

    try
    {
        return [BitConverter]::ToString(
            $sha.ComputeHash($Data)
        )
    }
    finally
    {
        $sha.Dispose()
    }
}

function Assert-FileInfo
{
    param($Stream)

    $response = Read-Frame -Stream $Stream

    if ($response.Type -ne 0x02 -or
        $response.Length -ne 40)
    {
        throw "Invalid FILE_INFO_RESP"
    }

    $sizeBytes = [byte[]](
        $response.Payload[0..7]
    )

    if ([BitConverter]::IsLittleEndian)
    {
        [Array]::Reverse($sizeBytes)
    }

    $fileSize = [BitConverter]::ToUInt64(
        $sizeBytes, 0
    )

    if ($fileSize -ne $sourceBytes.Length)
    {
        throw "Incorrect file size: $fileSize"
    }

    $actualHash = [BitConverter]::ToString(
        [byte[]]($response.Payload[8..39])
    )

    $expectedHash = Get-Sha256 -Data $sourceBytes

    if ($actualHash -ne $expectedHash)
    {
        throw "Incorrect SHA-256 metadata"
    }

    Write-Host "       File size: $fileSize"
    Write-Host "       SHA-256 verified"
}

function Assert-Segment
{
    param($Stream)

    $expectedOffset = 4096
    $expectedLength = 8192

    $received = 0
    $blocks = 0

    while ($true)
    {
        $response = Read-Frame -Stream $Stream

        if ($response.Type -eq 0x05)
        {
            if ($response.Length -ne 0)
            {
                throw "Invalid SEGMENT_END payload"
            }

            break
        }

        if ($response.Type -ne 0x04)
        {
            throw "Expected SEGMENT_DATA"
        }

        if ($response.Length -eq 0)
        {
            throw "Empty SEGMENT_DATA"
        }

        $plain = Decrypt-Data -Data $response.Payload

        if ($plain.Length -gt
            ($expectedLength - $received))
        {
            throw "Received too many bytes"
        }

        for ($i = 0; $i -lt $plain.Length; $i++)
        {
            $sourceIndex = `
                $expectedOffset + $received + $i

            if ($plain[$i] -ne $sourceBytes[$sourceIndex])
            {
                throw "Segment content mismatch"
            }
        }

        $received += $plain.Length
        $blocks++
    }

    if ($received -ne $expectedLength)
    {
        throw "Incomplete segment: $received bytes"
    }

    Write-Host "       Received bytes: $received"
    Write-Host "       Data blocks: $blocks"
    Write-Host "       Byte-for-byte match: True"
}

function Invoke-ProtocolTest
{
    param(
        [string]$Name,
        [string]$Address,
        [byte[]]$Frame,

        [ValidateSet("FileInfo", "Segment", "Error")]
        [string]$ExpectedResponse = "Error",

        [byte]$ExpectedError = 0,

        [switch]$Fragmented
    )

    $client = $null

    try
    {
        if ($Address -eq "::1")
        {
            $client = New-Object System.Net.Sockets.TcpClient `
                -ArgumentList (
                    [System.Net.Sockets.AddressFamily]::InterNetworkV6
                )
        }
        else
        {
            $client = New-Object System.Net.Sockets.TcpClient
        }

        $client.Connect($Address, 27015)

        $client.NoDelay = $true
        $client.ReceiveTimeout = 5000
        $client.SendTimeout = 5000

        $stream = $client.GetStream()

        if ($Fragmented)
        {
            for ($i = 0; $i -lt $Frame.Length; $i++)
            {
                $stream.Write($Frame, $i, 1)

                Start-Sleep -Milliseconds 30
            }
        }
        else
        {
            $stream.Write(
                $Frame,
                0,
                $Frame.Length
            )
        }

        switch ($ExpectedResponse)
        {
            "FileInfo"
            {
                Assert-FileInfo -Stream $stream
            }

            "Segment"
            {
                Assert-Segment -Stream $stream
            }

            "Error"
            {
                $response = Read-Frame -Stream $stream

                if ($response.Type -ne 0x06 -or
                    $response.Length -ne 1 -or
                    $response.Payload[0] -ne $ExpectedError)
                {
                    throw "Unexpected ERROR response"
                }

                Write-Host "       Error code: $ExpectedError"
            }
        }

        if ($stream.ReadByte() -ne -1)
        {
            throw "Expected server to close connection"
        }

        $script:Passed++

        Write-Host "[PASS] $Name" `
            -ForegroundColor Green
    }
    catch
    {
        $script:Failed++

        Write-Host "[FAIL] $Name - $_" `
            -ForegroundColor Red
    }
    finally
    {
        if ($null -ne $client)
        {
            $client.Close()
        }
    }
}

Write-Host ""
Write-Host "FastDownloader server protocol tests"
Write-Host "===================================="

$fileId = Encrypt-Text -Text "TestFile"

$fileInfoFrame = New-Frame `
    -Type 0x01 `
    -Payload $fileId

$segmentPayload = [byte[]](
    (Get-BigEndian64 -Value 4096) +
    (Get-BigEndian64 -Value 8192) +
    $fileId
)

$segmentFrame = New-Frame `
    -Type 0x03 `
    -Payload $segmentPayload

Invoke-ProtocolTest `
    -Name "IPv4 FILE_INFO_REQ" `
    -Address "127.0.0.1" `
    -Frame $fileInfoFrame `
    -ExpectedResponse FileInfo

Invoke-ProtocolTest `
    -Name "IPv6 FILE_INFO_REQ" `
    -Address "::1" `
    -Frame $fileInfoFrame `
    -ExpectedResponse FileInfo

Invoke-ProtocolTest `
    -Name "IPv4 SEGMENT_REQ" `
    -Address "127.0.0.1" `
    -Frame $segmentFrame `
    -ExpectedResponse Segment

Invoke-ProtocolTest `
    -Name "IPv6 SEGMENT_REQ" `
    -Address "::1" `
    -Frame $segmentFrame `
    -ExpectedResponse Segment

Invoke-ProtocolTest `
    -Name "Fragmented SEGMENT_REQ" `
    -Address "127.0.0.1" `
    -Frame $segmentFrame `
    -ExpectedResponse Segment `
    -Fragmented

$invalidType = [byte[]]@(
    0xFF, 0x00, 0x00, 0x00, 0x00
)

Invoke-ProtocolTest `
    -Name "Invalid message type" `
    -Address "127.0.0.1" `
    -Frame $invalidType `
    -ExpectedError 0x03

$invalidLength = [byte[]]@(
    0x01, 0x00, 0x00, 0x10, 0x01
)

Invoke-ProtocolTest `
    -Name "Invalid payload length" `
    -Address "::1" `
    -Frame $invalidLength `
    -ExpectedError 0x03

$invalidCipher = New-Frame `
    -Type 0x01 `
    -Payload ([byte[]]@(0x00, 0xFF))

Invoke-ProtocolTest `
    -Name "Invalid encrypted payload" `
    -Address "127.0.0.1" `
    -Frame $invalidCipher `
    -ExpectedError 0x03

$unexpectedMessage = [byte[]]@(
    0x05, 0x00, 0x00, 0x00, 0x00
)

Invoke-ProtocolTest `
    -Name "Unexpected SEGMENT_END" `
    -Address "::1" `
    -Frame $unexpectedMessage `
    -ExpectedError 0x03

$zeroLengthPayload = [byte[]](
    (Get-BigEndian64 -Value 0) +
    (Get-BigEndian64 -Value 0) +
    $fileId
)

$zeroLengthFrame = New-Frame `
    -Type 0x03 `
    -Payload $zeroLengthPayload

Invoke-ProtocolTest `
    -Name "Zero segment length" `
    -Address "127.0.0.1" `
    -Frame $zeroLengthFrame `
    -ExpectedError 0x03

Write-Host ""
Write-Host "===================================="
Write-Host "Passed: $script:Passed"
Write-Host "Failed: $script:Failed"
Write-Host "===================================="

if ($script:Failed -gt 0)
{
    exit 1
}

exit 0