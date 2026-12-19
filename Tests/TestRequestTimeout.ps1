$ErrorActionPreference = "Stop"

$passed = 0
$failed = 0

function Test-RequestTimeout {
    param(
        [string]$Address,
        [string]$Name,
        [bool]$Partial
    )

    $client = $null

    try {
        $ip = [System.Net.IPAddress]::Parse($Address)

        $client = [System.Net.Sockets.TcpClient]::new(
            $ip.AddressFamily
        )

        $client.Connect($ip, 27015)

        $timer = [System.Diagnostics.Stopwatch]::StartNew()

        $stream = $client.GetStream()
        $stream.ReadTimeout = 8000

        if ($Partial) {
            [byte[]]$header = @(0x01, 0x00, 0x00)

            $stream.Write(
                $header, 0, $header.Length
            )
        }

        [byte[]]$buffer = New-Object byte[] 1

        $closed = $false

        try {
            $received = $stream.Read($buffer, 0, 1)
            $closed = ($received -eq 0)
        }
        catch [System.IO.IOException] {
            $socketError = $_.Exception.InnerException

            if ($socketError -is [System.Net.Sockets.SocketException]) {
                $closed = (
                    $socketError.SocketErrorCode -eq
                    [System.Net.Sockets.SocketError]::ConnectionReset
                )
            }
        }

        $timer.Stop()

        $elapsed = $timer.Elapsed.TotalSeconds

        Write-Host ""
        Write-Host "Test: $Name"
        Write-Host "Connection closed: $closed"
        Write-Host ("Elapsed: {0:F3} s" -f $elapsed)

        if ($closed -and
            $elapsed -ge 4.5 -and
            $elapsed -le 6.5) {

            Write-Host "PASS" -ForegroundColor Green
            $script:passed++
        }
        else {
            Write-Host "FAIL" -ForegroundColor Red
            $script:failed++
        }
    }
    catch {
        Write-Host "FAIL: $Name - $_" -ForegroundColor Red
        $script:failed++
    }
    finally {
        if ($null -ne $client) {
            $client.Close()
        }
    }
}

Write-Host "FastDownloader request timeout tests"
Write-Host "===================================="

Test-RequestTimeout "127.0.0.1" "IPv4 idle client" $false
Test-RequestTimeout "::1" "IPv6 idle client" $false
Test-RequestTimeout "127.0.0.1" "IPv4 partial header" $true
Test-RequestTimeout "::1" "IPv6 partial header" $true

Write-Host ""
Write-Host "===================================="
Write-Host "Passed: $passed"
Write-Host "Failed: $failed"
Write-Host "===================================="

if ($failed -gt 0) {
    exit 1
}

exit 0