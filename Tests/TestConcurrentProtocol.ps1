$ErrorActionPreference = "Stop"

$clients = @()
$frames = @()
$passed = 0
$connections = 16

try
{
    Write-Host "Opening $connections connections..."

    for ($i = 0; $i -lt $connections; $i++)
    {
        if (($i % 2) -eq 0)
        {
            $client = New-Object System.Net.Sockets.TcpClient
            $address = "127.0.0.1"
        }
        else
        {
            $client = New-Object System.Net.Sockets.TcpClient `
                -ArgumentList ([System.Net.Sockets.AddressFamily]::InterNetworkV6)

            $address = "::1"
        }

        $clients += $client

        $client.Connect($address, 27015)

        $client.NoDelay = $true
        $client.ReceiveTimeout = 5000
        $client.SendTimeout = 5000

        # FILE_INFO_REQ with one encrypted letter.
        # Codes 1-16 represent letters A-P.

        $frame = [byte[]]@(
            0x01,
            0x00,
            0x00,
            0x00,
            0x01,
            ($i + 1)
        )

        $frames += ,$frame

        Write-Host "Connected client $($i + 1): $address"
    }

    Write-Host ""
    Write-Host "Sending incomplete headers..."

    for ($i = 0; $i -lt $connections; $i++)
    {
        $stream = $clients[$i].GetStream()

        $stream.Write($frames[$i], 0, 3)
    }

    Start-Sleep -Seconds 2

    foreach ($client in $clients)
    {
        if ($client.GetStream().DataAvailable)
        {
            throw "Unexpected response to incomplete header"
        }
    }

    Write-Host "Incomplete header check PASS"

    Write-Host ""
    Write-Host "Sending remaining bytes in reverse order..."

    for ($i = $connections - 1; $i -ge 0; $i--)
    {
        $stream = $clients[$i].GetStream()

        $stream.Write($frames[$i], 3, 3)
    }

    Write-Host ""
    Write-Host "Checking server responses..."

    for ($i = 0; $i -lt $connections; $i++)
    {
        $stream = $clients[$i].GetStream()

        $buffer = New-Object byte[] 6
        $received = 0

        while ($received -lt $buffer.Length)
        {
            $count = $stream.Read(
                $buffer,
                $received,
                $buffer.Length - $received
            )

            if ($count -eq 0)
            {
                throw "Unexpected connection closure"
            }

            $received += $count
        }

        $response = [BitConverter]::ToString($buffer)

        if ($response -ne "06-00-00-00-01-01")
        {
            throw "Invalid response: $response"
        }

        if ($stream.ReadByte() -ne -1)
        {
            throw "Expected server to close connection"
        }

        $passed++

        Write-Host "Client $($i + 1): PASS"
    }

    Write-Host ""
    Write-Host "RESULT: $passed/$connections PASS" `
        -ForegroundColor Green
}
catch
{
    Write-Host "TEST FAILED: $_" -ForegroundColor Red
    exit 1
}
finally
{
    foreach ($client in $clients)
    {
        $client.Close()
    }
}
