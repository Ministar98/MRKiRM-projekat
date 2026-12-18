param(
    [ValidateSet("IPv4", "IPv6")]
    [string]$Protocol = "IPv4",

    [ValidateSet(
        "FileInfo",
        "Segment",
        "IncompleteSegment",
        "OversizedSegment",
        "InvalidCipher",
        "InvalidHeader",
        "UnexpectedMessage",
        "Disconnected"
    )]
    [string]$Scenario = "FileInfo"
)

$ErrorActionPreference = "Stop"

function New-Frame {
    param(
        [byte]$Type,
        [byte[]]$Payload
    )

    $length = [BitConverter]::GetBytes(
        [uint32]$Payload.Length
    )

    if ([BitConverter]::IsLittleEndian) {
        [Array]::Reverse($length)
    }

    return [byte[]](
        @($Type) + $length + $Payload
    )
}

function Read-Exact {
    param(
        $Stream,
        [int]$Length
    )

    $buffer = New-Object byte[] $Length
    $offset = 0

    while ($offset -lt $Length) {
        $count = $Stream.Read(
            $buffer,
            $offset,
            $Length - $offset
        )

        if ($count -eq 0) {
            throw "Unexpected disconnect"
        }

        $offset += $count
    }

    return ,$buffer
}

function Send-Frame {
    param(
        $Stream,
        [byte]$Type,
        [byte[]]$Payload
    )

    [byte[]]$frame = New-Frame `
        -Type $Type `
        -Payload $Payload

    $Stream.Write($frame, 0, $frame.Length)
}

if ($Protocol -eq "IPv4") {
    $address = [System.Net.IPAddress]::Loopback
}
else {
    $address = [System.Net.IPAddress]::IPv6Loopback
}

$listener = New-Object System.Net.Sockets.TcpListener(
    $address, 27015
)

$client = $null

try {
    $listener.Start()

    Write-Host "Client response test server"
    Write-Host "Protocol: $Protocol"
    Write-Host "Scenario: $Scenario"
    Write-Host "Waiting for client..."

    $client = $listener.AcceptTcpClient()
    $client.ReceiveTimeout = 5000
    $client.SendTimeout = 5000

    $stream = $client.GetStream()

    [byte[]]$header = Read-Exact $stream 5

    [byte[]]$lengthBytes = $header[1..4]

    if ([BitConverter]::IsLittleEndian) {
        [Array]::Reverse($lengthBytes)
    }

    $length = [BitConverter]::ToUInt32(
        $lengthBytes, 0
    )

    if ($length -gt 4096) {
        throw "Invalid request length"
    }

    if ($length -gt 0) {
        $request = Read-Exact $stream $length
    }

    Write-Host "Request received"
    Write-Host "Message type: $($header[0])"

    switch ($Scenario) {

        "FileInfo" {
            [byte[]]$size = @(0,0,0,0,0,0,0,8)

            $sha = [System.Security.Cryptography.SHA256]::Create()

            try {
                $hash = $sha.ComputeHash(
                    [System.Text.Encoding]::ASCII.GetBytes(
                        "ABCDEFGH"
                    )
                )
            }
            finally {
                $sha.Dispose()
            }

            [byte[]]$payload = $size + $hash

            Send-Frame $stream 2 $payload
        }

        "Segment" {
            Send-Frame $stream 4 ([byte[]]@(1,2,3,4))

            Start-Sleep -Milliseconds 200

            Send-Frame $stream 4 ([byte[]]@(5,6,7,8))

            Send-Frame $stream 5 ([byte[]]@())
        }

        "IncompleteSegment" {
            Send-Frame $stream 4 ([byte[]]@(1,2,3,4))

            Send-Frame $stream 5 ([byte[]]@())
        }

        "OversizedSegment" {
            Send-Frame $stream 4 (
                [byte[]]@(1,2,3,4,5,6,7,8,9)
            )
        }

        "InvalidCipher" {
            Send-Frame $stream 4 ([byte[]]@(0,255))
        }

        "InvalidHeader" {
            [byte[]]$frame = @(255,0,0,0,0)

            $stream.Write(
                $frame, 0, $frame.Length
            )
        }

        "UnexpectedMessage" {
            Send-Frame $stream 5 ([byte[]]@())
        }

        "Disconnected" {
            Write-Host "Closing without response"
        }
    }

    Write-Host "Scenario completed"
}
finally {
    if ($null -ne $client) {
        $client.Close()
    }

    $listener.Stop()
}