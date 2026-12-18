 $ErrorActionPreference = "Stop"

$script:Passed = 0
$script:Failed = 0

function Encrypt-Text
{
    param([string]$Text)

    $alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"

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

function Invoke-ProtocolTest
{
    param(
        [string]$Name,
        [string]$Address,
        [byte[]]$Frame,
        [byte]$ExpectedError,
        [switch]$Fragmented
    )

    $client = $null

    try
    {
        if ($Address -eq "::1")
        {
            $client = New-Object System.Net.Sockets.TcpClient `
                -ArgumentList ([System.Net.Sockets.AddressFamily]::InterNetworkV6)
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

        $response = Read-Exact `
            -Stream $stream `
            -Length 6

        $expected = [byte[]]@(
            0x06,
            0x00,
            0x00,
            0x00,
            0x01,
            $ExpectedError
        )

        $actualHex = [BitConverter]::ToString($response)
        $expectedHex = [BitConverter]::ToString($expected)

        if ($actualHex -ne $expectedHex)
        {
            throw "Expected $expectedHex, received $actualHex"
        }

        if ($stream.ReadByte() -ne -1)
        {
            throw "Expected server to close connection"
        }

        $script:Passed++

        Write-Host "[PASS] $Name" `
            -ForegroundColor Green

        Write-Host "       Response: $actualHex"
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
Write-Host ""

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
    -ExpectedError 0x06

Invoke-ProtocolTest `
    -Name "IPv6 FILE_INFO_REQ" `
    -Address "::1" `
    -Frame $fileInfoFrame `
    -ExpectedError 0x06

Invoke-ProtocolTest `
    -Name "IPv4 SEGMENT_REQ" `
    -Address "127.0.0.1" `
    -Frame $segmentFrame `
    -ExpectedError 0x06

Invoke-ProtocolTest `
    -Name "IPv6 SEGMENT_REQ" `
    -Address "::1" `
    -Frame $segmentFrame `
    -ExpectedError 0x06

Invoke-ProtocolTest `
    -Name "Fragmented SEGMENT_REQ" `
    -Address "127.0.0.1" `
    -Frame $segmentFrame `
    -ExpectedError 0x06 `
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