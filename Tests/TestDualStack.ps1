param(
    [ValidateSet(2, 4, 8, 16)]
    [int]$Connections = 16
)

$ErrorActionPreference = "Stop"

$clients = @()
$messages = @()
$passed = 0

try
{
    Write-Host "Opening $Connections TCP connections..."

    for ($i = 0; $i -lt $Connections; $i++)
    {
        if (($i % 2) -eq 0)
        {
            $client = New-Object System.Net.Sockets.TcpClient
            $address = "127.0.0.1"
            $family = "IPv4"
        }
        else
        {
            $client = New-Object System.Net.Sockets.TcpClient `
                -ArgumentList ([System.Net.Sockets.AddressFamily]::InterNetworkV6)

            $address = "::1"
            $family = "IPv6"
        }

        $clients += $client

        $client.Connect($address, 27015)

        $client.ReceiveTimeout = 5000
        $client.SendTimeout = 5000

        $messages += ("Client" + [char](65 + $i))

        Write-Host "Connected client $($i + 1): $family"
    }

    Write-Host ""
    Write-Host "All $Connections connections are open."
    Write-Host "Sending messages..."

    for ($i = 0; $i -lt $Connections; $i++)
    {
        $stream = $clients[$i].GetStream()

        $data = [System.Text.Encoding]::ASCII.GetBytes(
            $messages[$i]
        )

        $stream.Write($data, 0, $data.Length)
    }

    Write-Host ""
    Write-Host "Checking responses..."

    for ($i = 0; $i -lt $Connections; $i++)
    {
        $stream = $clients[$i].GetStream()

        $expected = $messages[$i]

        $buffer = New-Object byte[] $expected.Length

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

        $response = [System.Text.Encoding]::ASCII.GetString(
            $buffer
        )

        if ($response -cne $expected)
        {
            throw "Invalid response from connection $($i + 1)"
        }

        $passed++

        Write-Host "Client $($i + 1): $response - PASS"
    }

    Write-Host ""
    Write-Host "Keeping all connections open for 5 seconds..."

    Start-Sleep -Seconds 5

    Write-Host ""
    Write-Host "RESULT: $passed/$Connections PASS" `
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

    Write-Host "All connections closed."
}