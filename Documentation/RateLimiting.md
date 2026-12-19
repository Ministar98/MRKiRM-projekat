# F10 - Server Rate Limiting

## 1. Objective

Implement configurable server-side transfer rate
limiting and demonstrate the effect of parallel
TCP connections on download performance.

## 2. Rate Limit Modes

| Mode | Description |
|---|---|
| Unlimited | No simulated transfer rate limit |
| Per Connection | Independent limit for each TCP connection |
| Global | Shared limit across all TCP connections |

Default mode: Unlimited.
Default configured rate: 100 KiB/s.
Supported rate range: 4-1024 KiB/s.

Rate limiting applies to file data payloads.
Protocol headers and TCP/IP overhead are excluded.

## 3. Implemented Components

### RateLimiter

Files:
- Server/ratelimiter.h
- Server/ratelimiter.cpp

Responsibilities:
- Token Bucket algorithm
- Token generation based on elapsed time
- Token consumption
- Waiting time calculation
- Configurable transfer rate
- Configurable bucket capacity

The default bucket capacity is 4096 bytes.

QElapsedTimer provides elapsed time measurements.

### GlobalRateLimiter

Files:
- Server/globalratelimiter.h
- Server/globalratelimiter.cpp

Responsibilities:
- Shared Token Bucket
- FIFO scheduling
- Prevention of duplicate queue entries
- Removal of disconnected clients
- Fair scheduling at block level

All IPv4 and IPv6 connections share the same
GlobalRateLimiter instance in Global mode.

### ClientHandler

Responsibilities:
- Request tokens before transferring file blocks
- Schedule delayed transfers using QTimer
- Avoid blocking the server event loop
- Respect socket write-buffer limits
- Remove disconnected clients from the FIFO queue

### ConnectionManager

Responsibilities:
- Store rate limit configuration
- Own the shared GlobalRateLimiter instance
- Provide configuration to ClientHandler objects

## 4. Token Bucket Algorithm

Tokens are generated according to the configured
number of bytes per second.

Available tokens are limited by bucket capacity.

Before sending a data block, the server checks
whether enough tokens are available.

If insufficient tokens are available, the server
calculates the required waiting time and schedules
the next transfer attempt using QTimer.

The server does not use blocking sleep operations
for rate limiting.

## 5. Architecture

```mermaid
flowchart TD
    A[ConnectionManager] --> B[IPv4 ClientHandler]
    A --> C[IPv6 ClientHandler]
    A --> D[GlobalRateLimiter]

    B --> E[Local RateLimiter]
    C --> F[Local RateLimiter]

    B -. Global mode .-> D
    C -. Global mode .-> D

    D --> G[FIFO Queue]
    D --> H[Shared Token Bucket]
```

## 6. Command Line Configuration

Unlimited mode:

    Server.exe --mode unlimited

Per Connection mode:

    Server.exe --mode per-connection --rate 100

Global mode:

    Server.exe --mode global --rate 100

Custom file directory:

    Server.exe --root E:\TestFiles

Available options:

    Server.exe --help
    Server.exe --version

The previous positional root directory argument
remains supported.

Invalid modes, invalid rates and nonexistent
directories are rejected.

## 7. Preliminary Performance Measurements

Test environment:

- Windows
- Qt 5.12.11
- MinGW GCC 7.3.0
- IPv4 and IPv6 loopback interfaces
- File size: 1048576 bytes
- Configured rate: 100 KiB/s

### Per Connection Mode

| Connections | Time (s) | Speed (KiB/s) |
|---:|---:|---:|
| 1 | 10.544 | 97.12 |
| 2 | 5.367 | 190.80 |
| 4 | 2.831 | 361.71 |
| 8 | 1.664 | 615.38 |

### Global Mode

| Connections | Time (s) | Speed (KiB/s) |
|---:|---:|---:|
| 1 | 10.476 | 97.75 |
| 2 | 10.495 | 97.57 |
| 4 | 10.628 | 96.35 |
| 8 | 10.726 | 95.47 |
| 16 | 10.953 | 93.49 |

The 16-connection measurement used IPv6.
The other measurements used IPv4.

### Configurable Rate Test

| Mode | Connections | Rate | Time (s) | Speed (KiB/s) |
|---|---:|---:|---:|---:|
| Unlimited | 4 | N/A | 0.393 | 2605.60 |
| Per Connection | 2 | 200 | 2.800 | 365.71 |
| Global | 4 | 200 | 5.507 | 185.95 |

All completed downloads passed SHA-256 verification.

## 8. Preliminary Performance Graphs

### Download Time

```mermaid
xychart-beta
    title "Download Time - 1 MiB"
    x-axis "TCP Connections" [1, 2, 4, 8]
    y-axis "Time (s)" 0 --> 12
    line [10.544, 5.367, 2.831, 1.664]
    line [10.476, 10.495, 10.628, 10.726]
```

First line: Per Connection.
Second line: Global.

### Download Throughput

```mermaid
xychart-beta
    title "Download Throughput - 1 MiB"
    x-axis "TCP Connections" [1, 2, 4, 8]
    y-axis "Throughput (KiB/s)" 0 --> 800
    line [97.12, 190.80, 361.71, 615.38]
    line [97.75, 97.57, 96.35, 95.47]
```

First line: Per Connection.
Second line: Global.

## 9. Concurrent IPv4 and IPv6 Transfers

Global mode, 100 KiB/s.

| Client | Connections | Time (s) | Speed (KiB/s) |
|---|---:|---:|---:|
| IPv4Client | 4 | 17.239 | 59.40 |
| IPv6Client | 4 | 17.306 | 59.17 |

Both clients successfully downloaded 1 MiB.

SHA-256 verification: PASS.
Byte-for-byte comparison: PASS.

The clients had separate measurement intervals.
Their individual average speeds cannot be summed
to determine the aggregate server throughput.

A common measurement interval will be used in F14.

## 10. Disconnection Recovery

An IPv4 client downloading a 10 MiB file using
16 parallel connections was forcibly terminated.

Without restarting the server, an IPv6 client
successfully downloaded a 1 MiB file using
four connections.

Results:
- Download time: 10.625 seconds
- Average speed: 96.38 KiB/s
- SHA-256 verification: PASS
- Server restart required: No

Disconnected clients did not permanently block
the shared FIFO queue.

## 11. Regression Tests

| Test module | Passed | Failed |
|---|---:|---:|
| CipherTests | 12 | 0 |
| ProtocolTests | 24 | 0 |
| FileManagerTests | 18 | 0 |
| SegmentPlannerTests | 16 | 0 |
| RateLimiterTests | 14 | 0 |
| GlobalRateLimiterTests | 12 | 0 |
| TestServerProtocol | 10 | 0 |
| TestConcurrentProtocol | 16 | 0 |
| TestSegmentIntegrity | 4 | 0 |
| TestConcurrentTransfer | 16 | 0 |
| Total | 142 | 0 |

QtTest initialization and cleanup methods are
included in the totals.

TestSegmentIntegrity verifies existing files.

Concurrent transfer regression:
- IPv4 clients: 8
- IPv6 clients: 8
- Verified bytes: 10485760
- Elapsed time: 1.7856015 seconds
- Result: 16/16 PASS

## 12. Limitations at the End of F10

## 12. Limitations at the End of F10

- Timer scheduling introduces timing overhead.
- Bucket capacity limits short-term bursts.
- Global FIFO scheduling uses timed polling.
- Global fairness is implemented at block level.
- Actual throughput may be below configured limits.
- Large numbers of clients at low global rates
  may trigger client inactivity timeouts.
- Forced client termination may leave temporary
  files requiring cleanup.
- Preliminary measurements are not final benchmarks.
- Mermaid chart rendering had not been verified.

These limitations describe the project state at the
completion of F10.

Subsequent development addressed several of these areas:
- F12 introduced additional error handling and recovery.
- F14 introduced repeated performance measurements,
  aggregate throughput analysis and final benchmark graphs.

The preliminary measurements in this document are
preserved as historical F10 results. Final benchmark
results are documented in PerformanceAnalysis.md.

## 13. Conclusion

Per Connection mode demonstrates the benefit
of parallel TCP connections when each connection
has an independent bandwidth limit.

Global mode demonstrates that additional TCP
connections cannot increase the configured
aggregate bandwidth.

IPv4 and IPv6 transfers remain functional.

All 142 regression test checks passed.

F10 status: PASS.
