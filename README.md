# Fast Downloader

IPv4/IPv6 Fast Downloader with Dual-Stack TCP Server
and Homophonic Encryption/Decryption.

## Project components
- IPv4 TCP Client
- IPv6 TCP Client
- Dual-Stack TCP Server
- Homophonic Cipher
- Application Protocol
- Parallel File Download
- Server Rate Limiting
- Performance Analysis

## Development environment
- Windows 10
- C++11
- Qt 5.12.11
- MinGW 7.3.0 32-bit
- QMake 3.1

## Development status
F7 - IPv4 and IPv6 client applications implemented and tested.
- F8 - Encrypted segment transfer implemented and tested.
## F9 - Parallel File Downloading

Status: PASS

Implemented:
- Segment planning for 1-16 TCP connections.
- Asynchronous parallel downloading.
- Temporary segment storage.
- Ordered file reconstruction.
- SHA-256 integrity verification.
- Safe output file replacement.
- IPv4 and IPv6 download commands.
- Download progress and transfer statistics.
- Failure detection and temporary file cleanup.

Validation:
- 10 successful complete file downloads.
- 8 successful negative test scenarios.
- 116/116 regression checks passed.
- No failed regression checks.

Documentation: Documentation/ParallelDownloading.md
## F10 - Server Rate Limiting

Status: Completed

Implemented:
- Token Bucket rate limiting
- Unlimited transfer mode
- Per Connection rate limiting
- Global rate limiting
- Shared FIFO scheduling
- Non-blocking transfer scheduling
- Configurable transfer rate
- Server command line configuration
- Concurrent IPv4 and IPv6 transfers
- Server recovery after client disconnection

Validation:
- RateLimiterTests: 14/14 PASS
- GlobalRateLimiterTests: 12/12 PASS
- Complete regression suite: 142/142 PASS

Documentation:
[Rate Limiting](Documentation/RateLimiting.md)
## Graphical User Interfaces

All three applications support graphical mode using the `--gui` argument.

From the build directory:

```cmd
Server\release\Server.exe --gui
IPv4Client\release\IPv4Client.exe --gui
IPv6Client\release\IPv6Client.exe --gui
```

The client GUI provides parallel download configuration, total and individual segment progress, transfer statistics, cancellation and SHA-256 verification.

The server GUI provides Start/Stop controls, rate limiting configuration, active IPv4/IPv6 connection monitoring and event logging.

Existing CLI functionality remains supported.

F11 regression testing: 142/142 PASS.

See [Graphical User Interfaces](Documentation/GraphicalUserInterfaces.md) for implementation details and test results.

## F12 - Error Handling and Recovery

Status: Completed

Implemented:

- Server request timeout (5 seconds).
- Maximum of 64 active server connections.
- Server transfer watchdog (30 seconds).
- Server and client closing timeouts (5 seconds).
- Centralized server resource cleanup.
- Improved TCP socket error handling.
- Request and download generation tracking.
- Safe download cancellation and subsequent retry.
- Disk space validation before segment downloading.
- Improved file system error reporting.
- Safe output file replacement and temporary storage cleanup.
- Additional automated negative and recovery tests.

Validation:

- QtTest applications: 121/121 PASS.
- Network regression: 52/52 PASS.
- Transfer timeout: 2/2 PASS.
- Closing timeout: 8/8 PASS.
- Abrupt disconnection and recovery: 4/4 PASS.
- Simulated server responses: 16/16 PASS.
- Complete download failure scenarios: 3/3 PASS.
- Final regression: 206/206 PASS.
- No failed final regression checks.
- Final build completed without reported compiler errors or warnings.

The regression total includes 16 QtTest initialization and cleanup entries.

Documentation: [Error Handling and Recovery](Documentation/ErrorHandlingAndRecovery.md)

Next phase: F13 - Complete Functional and Integration Tests.
## F13 - Functional and Integration Testing

Completed functional, regression, integration, boundary, concurrent client, long-run and manual GUI testing.

| Test suite | Result |
|---|---:|
| Regression groups | 38/38 PASS |
| QtTest entries | 121/121 PASS |
| End-to-end testing | 60/60 PASS |
| Boundary testing | 92/92 PASS |
| Mixed client scenarios | 6/6 PASS |
| Rate-limit integration | 26/26 PASS |
| Long-run testing | 176/176 PASS |
| Client inactivity timeout | 2/2 PASS |
| Manual GUI testing | 7/7 PASS |

The client transfer inactivity timeout was increased to 90000 milliseconds to support heavily contended global rate-limited transfers.

Detailed documentation: [Functional and Integration Testing](Documentation/FunctionalAndIntegrationTesting.md).

**Status: Completed.**

## F14 - Performance Analysis

Status: Completed

Validation:
- 270/270 benchmark executions passed.
- 90 measurement groups analyzed.
- IPv4 and IPv6 tested.
- Unlimited, per-connection and global rate limiting evaluated.
- File sizes of 1 MiB, 5 MiB and 10 MiB tested.
- Parallel connection counts from 1 to 16 evaluated.

Documentation: [Performance Analysis](Documentation/PerformanceAnalysis.md)

Benchmark scripts: Benchmarks/
