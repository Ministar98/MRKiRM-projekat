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
