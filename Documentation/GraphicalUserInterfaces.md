# F11 – Graphical User Interfaces

## 1. Overview

The FastDownloader project provides graphical user interfaces for all three applications using Qt Widgets 5.12.11:

- IPv4Client
- IPv6Client
- Dual-stack TCP Server

The existing command-line interfaces remain supported. Graphical mode is activated using the `--gui` command-line argument.

## 2. Client graphical interface

Both client applications share the ClientWindow implementation.

Supported features:

- Server IP address configuration.
- IPv4 and IPv6 address validation.
- File identifier selection.
- Selection of 1–16 parallel TCP connections.
- Output file selection.
- Download and Cancel controls.
- Total download progress.
- Individual segment progress.
- Segment offset, length and status.
- Downloaded byte count.
- Average download speed.
- Elapsed and estimated remaining time.
- SHA-256 verification.
- Event and error logging.
- Confirmation before overwriting an existing file.

ClientWindow communicates with DownloadManager using Qt signals and slots. Existing networking, encryption, segment planning and file reconstruction components are reused.

## 3. Server graphical interface

The ServerWindow implementation provides:

- Root directory configuration.
- Server Start and Stop controls.
- Unlimited, Per connection and Global rate limiting modes.
- Configurable rate limit from 4 to 1024 KiB/s.
- Server running status.
- Active IPv4 connection counter.
- Active IPv6 connection counter.
- Total active connection counter.
- Active connection table.
- Connection identifiers, addresses, ports and protocol families.
- Timestamped connection and disconnection events.

ConnectionManager provides active connection information through Qt signals and a connection information collection.

IPv4-mapped IPv6 addresses are normalized for display as IPv4 addresses.

## 4. Application execution

From the build directory:

```cmd
Server\release\Server.exe --gui
IPv4Client\release\IPv4Client.exe --gui
IPv6Client\release\IPv6Client.exe --gui
```

Existing CLI execution remains supported:

```cmd
Server\release\Server.exe --mode unlimited
IPv4Client\release\IPv4Client.exe download OneMiB 4
IPv6Client\release\IPv6Client.exe download OneMiB 4
```

## 5. Functional testing

| Test | Result |
|---|---|
| IPv4 graphical download | PASS |
| IPv6 graphical download | PASS |
| Individual segment progress | PASS |
| Total download progress | PASS |
| Download cancellation | PASS |
| Download after cancellation | PASS |
| Server Start and Stop | PASS |
| Eight simultaneous IPv4/IPv6 connections | PASS |
| Active connection counters | PASS |
| Active connection table | PASS |
| Connection event logging | PASS |
| Unlimited rate limiting mode | PASS |
| Per connection rate limiting mode | PASS |
| Global rate limiting mode | PASS |
| Server interruption during transfer | PASS |
| Client disconnection detection | PASS |
| Download after server restart | PASS |
| Incomplete output file prevention | PASS |
| Temporary segment cleanup | PASS |
| SHA-256 verification | PASS |
| Byte-for-byte file comparison | PASS |

## 6. Preliminary GUI performance measurements

Test configuration:

- File size: 1 MiB.
- Parallel segment connections: 4.
- Configured rate limit: 100 KiB/s for limited modes.
- Local loopback network.

| Mode | Measured times (s) | Representative time (s) |
|---|---|---:|
| Unlimited | 0.34, 0.28 | 0.31 |
| Per connection | 2.60, 2.78, 2.81 | 2.73 |
| Global | Approximately 11 | Approximately 11 |

These measurements confirm the expected behavior of the graphical rate limiting controls. Formal performance benchmarks will be conducted in phase F14.

## 7. Regression testing

| Test suite | Passed | Failed |
|---|---:|---:|
| CipherTests | 12 | 0 |
| ProtocolTests | 24 | 0 |
| FileManagerTests | 18 | 0 |
| SegmentPlannerTests | 16 | 0 |
| RateLimiterTests | 14 | 0 |
| GlobalRateLimiterTests | 12 | 0 |
| ServerProtocol | 10 | 0 |
| ConcurrentProtocol | 16 | 0 |
| SegmentIntegrity | 4 | 0 |
| ConcurrentTransfer | 16 | 0 |
| Total | 142 | 0 |

Qt test totals include initialization and cleanup entries. SegmentIntegrity verifies previously downloaded files.

The concurrent transfer test successfully verified 10 MiB of data using 16 client processes, consisting of eight IPv4 and eight IPv6 clients.

Elapsed time: 2.027959 seconds.

## 8. Final CLI verification

| Parameter | IPv4 | IPv6 |
|---|---:|---:|
| File size (bytes) | 1048576 | 1048576 |
| Segment connections | 4 | 4 |
| Elapsed time (s) | 0.397 | 0.426 |
| Average speed (KiB/s) | 2579.35 | 2403.76 |
| SHA-256 verification | PASS | PASS |
| Byte-for-byte comparison | PASS | PASS |

## 9. Limitations at the End of F11

- File assembly and final hash verification are synchronous
  operations and may temporarily affect GUI responsiveness
  for large files.
- The server connection table displays TCP connection status
  rather than detailed transfer states.

These limitations describe the project state at the completion
of F11.

Subsequent development introduced additional error handling
and recovery in F12 and formal performance benchmarking in F14.

## 10. Conclusion

Phase F11 successfully introduces graphical interfaces for the IPv4 client, IPv6 client and dual-stack TCP server while preserving existing CLI functionality.

Functional testing and regression testing were completed successfully.

**Phase status: PASS.**