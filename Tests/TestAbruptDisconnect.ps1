$ErrorActionPreference = "Stop"

function Test-AbruptDisconnect {
    param([string]$Address)

    $ip = [System.Net.IPAddress]::Parse($Address)

    $client = [System.Net.Sockets.TcpClient]::new(
        $ip.AddressFamily
    )

    try {
        $client.Connect($ip, 27015)

        Write-Host "Connected: $Address"
        Write-Host "Local endpoint: $($client.Client.LocalEndPoint)"

        $stream = $client.GetStream()
        $stream.ReadTimeout = 5000

        # SEGMENT_REQ: TenMiB
        # Offset: 0
        # Length: 10485760

        [byte[]]$request = @(
            0x03, 0x00, 0x00, 0x00, 0x16,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0xA0, 0x00, 0x00,
            20, 31, 40, 13, 35, 2
        )

        $stream.Write(
            $request, 0, $request.Length
        )

        [byte[]]$buffer = New-Object byte[] 4096

        $received = $stream.Read(
            $buffer, 0, $buffer.Length
        )

        if ($received -le 0 -or $buffer[0] -ne 0x04) {
            throw "Expected SEGMENT_DATA"
        }

        Write-Host "Received $received bytes"

        Start-Sleep -Seconds 2

        # Force TCP reset instead of graceful close.

        $client.Client.LingerState =
            [System.Net.Sockets.LingerOption]::new(
                $true, 0
            )

        $client.Close()

        Write-Host "Connection forcibly closed"
        Write-Host "[PASS] Abrupt disconnect simulated"
    }
    finally {
        $client.Close()
    }
}

Write-Host "FastDownloader abrupt disconnect tests"
Write-Host "======================================"

Test-AbruptDisconnect "127.0.0.1"

Start-Sleep -Seconds 1

Test-AbruptDisconnect "::1"

Start-Sleep -Seconds 1

Write-Host "======================================"
Write-Host "Both disconnect scenarios executed."
Write-Host "Check server log for resource cleanup."