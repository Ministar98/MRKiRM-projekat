param(
    [ValidateSet("IPv4", "IPv6")]
    [string]$Protocol = "IPv4"
)

$ErrorActionPreference = "Stop"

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

    Write-Host "Timeout test server started"
    Write-Host "Protocol: $Protocol"
    Write-Host "Address: $address"
    Write-Host "Port: 27015"
    Write-Host "Waiting for client..."

    $client = $listener.AcceptTcpClient()

    Write-Host "Client connected"
    Write-Host "No response will be sent"
    Write-Host "Waiting for 100 seconds..."

    Start-Sleep -Seconds 100

    Write-Host "Timeout test server finished"
}
finally {
    if ($null -ne $client) {
        $client.Close()
    }

    $listener.Stop()
}