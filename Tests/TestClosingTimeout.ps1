param(
    [ValidateSet("IPv4", "IPv6")]
    [string]$Protocol = "IPv4"
)

$ErrorActionPreference = "Stop"

$address = if ($Protocol -eq "IPv4") {
    "127.0.0.1"
} else {
    "::1"
}

$ip = [System.Net.IPAddress]::Parse($address)

foreach ($segmentLength in @(98304, 114688, 131072, 147456)) {

    $client = [System.Net.Sockets.TcpClient]::new(
        $ip.AddressFamily
    )

    try {
        $client.ReceiveBufferSize = 1024
        $client.Connect($ip, 27015)

        Write-Host ""
        Write-Host "Protocol: $Protocol"
        Write-Host "Segment length: $segmentLength"
        Write-Host "Endpoint: $($client.Client.LocalEndPoint)"

        $stream = $client.GetStream()

        [byte[]]$offset = New-Object byte[] 8

        [byte[]]$length = [BitConverter]::GetBytes(
            [UInt64]$segmentLength
        )

        if ([BitConverter]::IsLittleEndian) {
            [Array]::Reverse($length)
        }

        # Homophonic encoding of TenMiB
        [byte[]]$fileId = @(20, 31, 40, 13, 35, 2)

        [byte[]]$request = @(
            0x03, 0x00, 0x00, 0x00, 0x16
        ) + $offset + $length + $fileId

        $stream.Write(
            $request, 0, $request.Length
        )

        Write-Host "Request sent. Not reading data."

        Start-Sleep -Seconds 8

        Write-Host "Available bytes: $($client.Available)"
        Write-Host "Observation completed."
    }
    finally {
        $client.Close()
    }

    Start-Sleep -Milliseconds 500
}

Write-Host ""
Write-Host "Check server log for Closing timeout."