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