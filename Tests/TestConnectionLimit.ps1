$ErrorActionPreference = "Stop"

$clients = @()
$passed = 0
$failed = 0

function New-TestClient {
    param([string]$Address)

    $ip = [System.Net.IPAddress]::Parse($Address)

    $client = [System.Net.Sockets.TcpClient]::new(
        $ip.AddressFamily
    )

    $client.Connect($ip, 27015)

    return $client
}

function Test-Closed {
    param($Client)

    $socket = $Client.Client

    try {
        return (
            $socket.Poll(
                500000,
                [System.Net.Sockets.SelectMode]::SelectRead
            ) -and $socket.Available -eq 0
        )
    }
    catch {
        return $true
    }
}

function Assert-Test {
    param(
        [string]$Name,
        [bool]$Condition
    )

    if ($Condition) {
        Write-Host "[PASS] $Name" -ForegroundColor Green
        $script:passed++
    }
    else {
        Write-Host "[FAIL] $Name" -ForegroundColor Red
        $script:failed++
    }
}

Write-Host "FastDownloader connection limit tests"
Write-Host "====================================="

$timer = [System.Diagnostics.Stopwatch]::StartNew()

try {
    Write-Host "Opening 64 connections..."

    for ($i = 0; $i -lt 64; $i++) {

        if ($i % 2 -eq 0) {
            $address = "127.0.0.1"
        }
        else {
            $address = "::1"
        }

        $clients += New-TestClient $address
    }

    Start-Sleep -Milliseconds 200

    $active = 0

    foreach ($client in $clients) {
        if (-not $client.Client.Poll(
            0,
            [System.Net.Sockets.SelectMode]::SelectRead
        )) {
            $active++
        }
    }

    Write-Host "Active connections: $active"

    Assert-Test "64 connections accepted" ($active -eq 64)

    $extraIPv4 = New-TestClient "127.0.0.1"

    try {
        Assert-Test "Additional IPv4 rejected" (
            Test-Closed $extraIPv4
        )
    }
    finally {
        $extraIPv4.Close()
    }

    $extraIPv6 = New-TestClient "::1"

    try {
        Assert-Test "Additional IPv6 rejected" (
            Test-Closed $extraIPv6
        )
    }
    finally {
        $extraIPv6.Close()
    }

    Write-Host "Closing one existing connection..."

    $clients[0].Close()

    Start-Sleep -Milliseconds 200

    $replacement = New-TestClient "::1"

    try {
        Start-Sleep -Milliseconds 100

        Assert-Test "New connection accepted after release" (
            -not (Test-Closed $replacement)
        )
    }
    finally {
        $replacement.Close()
    }

    $remaining = 0

    for ($i = 1; $i -lt 64; $i++) {
        if (-not $clients[$i].Client.Poll(
            0,
            [System.Net.Sockets.SelectMode]::SelectRead
        )) {
            $remaining++
        }
    }

    Assert-Test "Existing connections preserved" (
        $remaining -eq 63
    )
}
catch {
    Write-Host "ERROR: $_" -ForegroundColor Red
    $failed++
}
finally {
    foreach ($client in $clients) {
        $client.Close()
    }

    $timer.Stop()
}

$elapsed = $timer.Elapsed.TotalSeconds

Write-Host ""
Write-Host ("Elapsed: {0:F3} s" -f $elapsed)

Assert-Test "Completed before request timeout" (
    $elapsed -lt 4.5
)

Write-Host ""
Write-Host "====================================="
Write-Host "Passed: $passed"
Write-Host "Failed: $failed"
Write-Host "====================================="

if ($failed -gt 0) {
    exit 1
}

exit 0