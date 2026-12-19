param(
    [Parameter(Mandatory=$true)]
    [ValidateSet("Interrupted", "WrongHash", "InsufficientDiskSpace")]
    [string]$Scenario
)

$ErrorActionPreference = "Stop"

function Read-Exact {
    param($Stream, [int]$Count)

    $buffer = New-Object byte[] $Count
    $offset = 0

    while ($offset -lt $Count) {
        $n = $Stream.Read(
            $buffer, $offset, $Count - $offset
        )

        if ($n -le 0) {
            throw "Unexpected disconnection"
        }

        $offset += $n
    }

    return ,$buffer
}

function Read-Frame {
    param($Stream)

    $header = Read-Exact $Stream 5

    $length = [int]$header[1] * 16777216 +
              [int]$header[2] * 65536 +
              [int]$header[3] * 256 +
              [int]$header[4]

    if ($length -gt 4096) {
        throw "Invalid frame length"
    }

    $payload = Read-Exact $Stream $length

    return @{
        Type = $header[0]
        Payload = $payload
    }
}

function Send-Frame {
    param(
        $Stream,
        [byte]$Type,
        [byte[]]$Payload
    )

    $length = $Payload.Length

    $header = [byte[]]@(
        $Type,
        (($length -shr 24) -band 255),
        (($length -shr 16) -band 255),
        (($length -shr 8) -band 255),
        ($length -band 255)
    )

    $Stream.Write($header, 0, 5)

    if ($length -gt 0) {
        $Stream.Write($Payload, 0, $length)
    }

    $Stream.Flush()
}

$listener = New-Object System.Net.Sockets.TcpListener(
    [System.Net.IPAddress]::Loopback, 27015
)

try {
    $listener.Start()

    Write-Host "Mock server started: $Scenario"

    # Metadata connection
    $client = $listener.AcceptTcpClient()

    try {
        $stream = $client.GetStream()
        $stream.ReadTimeout = 10000

        $request = Read-Frame $stream

        if ($request.Type -ne 1) {
            throw "Expected FILE_INFO_REQ"
        }

# FILE_INFO_RESP: 8-byte size + 32-byte SHA-256
$metadata = New-Object byte[] 40

if ($Scenario -eq "InsufficientDiskSpace") {
    # File size = 2^60 bytes (1 EiB)
    # Big-endian representation
    $metadata[0] = 16

    Write-Host "Simulating file size of 1 EiB"
}
else {
    # File size = 8 bytes
    $metadata[7] = 8
}

        Send-Frame $stream 2 $metadata

        Write-Host "Metadata sent"
    }
    finally {
        $client.Close()
    }
if ($Scenario -eq "InsufficientDiskSpace") {
    Write-Host "Checking that no segment requests arrive"

    $timer = [System.Diagnostics.Stopwatch]::StartNew()

    while ($timer.ElapsedMilliseconds -lt 5000) {
        if ($listener.Pending()) {
            $unexpectedClient = $listener.AcceptTcpClient()
            $unexpectedClient.Close()

            throw "FAIL: Unexpected segment connection"
        }

        Start-Sleep -Milliseconds 50
    }

    $timer.Stop()

    Write-Host "PASS: No segment connections established"
    Write-Host "Client must report insufficient disk space"

    return
}

    # Segment connection
    $client = $listener.AcceptTcpClient()

    try {
        $stream = $client.GetStream()
        $stream.ReadTimeout = 10000

        $request = Read-Frame $stream

        if ($request.Type -ne 3) {
            throw "Expected SEGMENT_REQ"
        }

        if ($Scenario -eq "Interrupted") {
            Send-Frame $stream 4 ([byte[]]@(1,2,3,4))

            Write-Host "Sent 4 of 8 bytes"
            Write-Host "Simulating interrupted transfer"
        }
        else {
            Send-Frame $stream 4 (
                [byte[]]@(1,2,3,4,5,6,7,8)
            )

            Send-Frame $stream 5 ([byte[]]@())

            Write-Host "Complete segment sent"
            Write-Host "Client must reject incorrect SHA-256"
        }
    }
    finally {
        $client.Close()
    }
}
finally {
    $listener.Stop()
    Write-Host "Mock server stopped"
}