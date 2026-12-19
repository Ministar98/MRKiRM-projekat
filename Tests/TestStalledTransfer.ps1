param(
    [ValidateSet("IPv4", "IPv6")]
    [string]$Protocol = "IPv4"
)

$ErrorActionPreference = "Stop"

if ($Protocol -eq "IPv4") {
    $address = "127.0.0.1"
}
else {
    $address = "::1"
}

$ip = [System.Net.IPAddress]::Parse($address)

$client = [System.Net.Sockets.TcpClient]::new(
    $ip.AddressFamily
)

function Get-BigEndian64 {
    param([UInt64]$Value)

    [byte[]]$bytes = [BitConverter]::GetBytes($Value)

    if ([BitConverter]::IsLittleEndian) {
        [Array]::Reverse($bytes)
    }

    return $bytes
}

try {
    $client.ReceiveBufferSize = 1024

    $client.Connect($ip, 27015)

    Write-Host "Connected using $Protocol"
    Write-Host "Receive buffer: $($client.ReceiveBufferSize)"
    Write-Host "Local endpoint: $($client.Client.LocalEndPoint)"

    $stream = $client.GetStream()

    [byte[]]$fileId = @(
        20, 31, 40, 13, 35, 2
    )

    [byte[]]$offset = Get-BigEndian64 0
    [byte[]]$length = Get-BigEndian64 10485760

    [byte[]]$payload = $offset + $length + $fileId

    [byte[]]$header = @(
        0x03, 0x00, 0x00, 0x00, $payload.Length
    )

    [byte[]]$request = $header + $payload

    $stream.Write($request, 0, $request.Length)

    Write-Host "SEGMENT_REQ sent"
    Write-Host "Requested bytes: 10485760"
    Write-Host "Client will not read incoming data."

    for ($i = 5; $i -le 45; $i += 5) {
        Start-Sleep -Seconds 5

        Write-Host (
            "Elapsed: {0} s | Available bytes: {1}" -f
            $i, $client.Available
        )
    }

    Write-Host ""
    Write-Host "Observation completed."
    Write-Host "Check server log for timeout messages."
}
finally {
    $client.Close()
}