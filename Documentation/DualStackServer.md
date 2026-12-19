# Dual-Stack TCP Server

## 1. Overview

The FastDownloader server supports IPv4 and IPv6 TCP connections using a single QTcpServer listening socket.

The server uses an asynchronous, event-driven architecture based on Qt signals and slots.

Multiple clients are handled independently through separate ClientHandler instances without requiring a dedicated thread for each connection.

The server provides:

- File metadata retrieval.
- Encrypted file segment transmission.
- SHA-256 file integrity information.
- Per-connection and global rate limiting.
- Active connection management.
- Request and transfer timeout handling.
- Graphical server monitoring.

## 2. Server architecture

| Component | Responsibility |
|---|---|
| main.cpp | Application initialization and command-line configuration |
| ConnectionManager | TCP connection management and active connection limits |
| ClientHandler | Individual client communication and file transfer |
| MessageParser | TCP stream reconstruction |
| Protocol | Message serialization, parsing and validation |
| FileManager | File access, metadata retrieval and segment reading |
| HomophonicCipher | Encryption and decryption |
| RateLimiter | Per-connection rate limiting |
| GlobalRateLimiter | Shared global rate limiting |
| ServerWindow | Graphical server interface |

## 3. Configuration

| Parameter | Value |
|---|---|
| Transport protocol | TCP |
| Listening address | QHostAddress::Any |
| Listening port | 27015 |
| Listening sockets | 1 |
| IPv4 test address | 127.0.0.1 |
| IPv6 test address | ::1 |
| Maximum pending connections | 64 |
| Maximum active connections | 64 |
| Tested simultaneous connections | Up to 16 |
| Socket read buffer | 65536 bytes |
| Application read chunk | 8192 bytes |
| Maximum protocol payload | 4096 bytes |
| File transfer block size | 4096 bytes |
| Maximum pending output data | 65536 bytes |

The server uses one listening socket for both address families. The maximum pending connection setting and the maximum active connection limit are separate configuration constraints.

The default file directory is the project's TestFiles directory. It can also be specified using the `--root` option or a positional directory argument.

## 4. Component diagram

```mermaid
flowchart TD
    A[IPv4 Client] --> C[QTcpServer]
    B[IPv6 Client] --> C
    C --> D[ConnectionManager]

    D --> E[ClientHandler 1]
    D --> F[ClientHandler N]

    E --> G[QTcpSocket 1]
    E --> H[MessageParser 1]
    F --> I[QTcpSocket N]
    F --> J[MessageParser N]

    H --> K[Protocol]
    J --> K

    K --> L[FileManager]
    L --> M[File System]

    K --> N[HomophonicCipher]

    E --> O[RateLimiter 1]
    F --> P[RateLimiter N]

    E --> Q[GlobalRateLimiter]
    F --> Q
    Q --> R[Shared Token Bucket]
```

## 5. Connection management

The ConnectionManager accepts incoming TCP connections and creates an independent ClientHandler for each accepted socket.

Active handlers are stored in a QSet. Connection information is maintained separately for graphical monitoring and connection logging.

Each ClientHandler owns its QTcpSocket and MessageParser instance.

The server supports up to 64 active client connections. Additional connections are rejected when the limit is reached.

When a connection is closed, the handler is removed from the active connection set and scheduled for deletion using deleteLater().

## 6. Application protocol integration

The server supports the following application protocol messages:

- FILE_INFO_REQ
- FILE_INFO_RESP
- SEGMENT_REQ
- SEGMENT_DATA
- SEGMENT_END
- ERROR

For FILE_INFO_REQ, the server decrypts and validates the file identifier, locates the corresponding file and calculates its size and SHA-256 hash.

For SEGMENT_REQ, the server validates the requested file identifier, offset and length. It opens the requested file segment and transmits its contents in blocks.

File identifiers are resolved within the configured root directory. Symbolic links are rejected.

Before transmission, file contents are checked against the character set supported by the homophonic cipher.

Segment data is encrypted using the shared homophonic cipher implementation. The server sends SEGMENT_END after successfully queuing the complete segment.

Invalid requests and file access failures result in an appropriate ERROR response.

## 7. TCP stream handling

Each connection uses an independent MessageParser instance.

The parser supports:

- Complete application messages.
- Fragmented headers.
- Fragmented payloads.
- Multiple messages in a TCP stream.
- Invalid header detection.
- Incomplete message detection.

Socket reads are limited to 8192 bytes per call.

The Qt socket receive buffer is limited to 65536 bytes per connection.

The server limits pending outgoing data to 65536 bytes per client and sends file data in blocks of up to 4096 bytes.

Transfer scheduling is performed through the Qt event loop, allowing multiple clients to make progress asynchronously.

## 8. Timeout and resource management

The server implements timeout handling for client requests and outgoing transfers.

| Parameter | Value |
|---|---:|
| Initial request timeout | 5000 ms |
| Transfer inactivity watchdog | 30000 ms |
| Connection closing timeout | 5000 ms |
| Maximum active connections | 64 |

The server also handles abrupt client disconnections, socket errors and interrupted transfers.

Timers are stopped and file and rate-limiter resources are released when a connection finishes or is aborted.

## 9. Rate limiting

The server supports three rate limiting modes:

| Mode | Description |
|---|---|
| Unlimited | No transfer rate restriction |
| Per-Connection | Each active connection has an independent rate limit |
| Global | All active connections share one rate limit |

Both limited modes use a Token Bucket algorithm.

In Global mode, a shared FIFO scheduling mechanism coordinates access to available transfer tokens.

The default configured rate is 100 KiB/s. Supported configured values range from 4 to 1024 KiB/s.

Rate limiting can be configured through command-line options or the graphical server interface.

## 10. Command-line configuration

The server supports the following options:

| Option | Description |
|---|---|
| `--mode unlimited` | Disable rate limiting |
| `--mode per-connection` | Apply an independent limit to each connection |
| `--mode global` | Apply a shared global limit |
| `--rate 100` | Configure the rate in KiB/s |
| `--root path` | Specify the downloadable file directory |
| `--help` | Display command-line help |
| `--version` | Display application version |
| `--gui` | Start the graphical interface |

The default rate limiting mode is Unlimited.

## 11. Testing environment

- Date: 18.12.2026
- Qt: 5.12.11
- Compiler: MinGW GCC 7.3.0
- Architecture: 32-bit
- Build configuration: Release
- Operating system: Windows

## 12. Dual-stack transport tests

The initial Echo server was used to verify IPv4 and IPv6 connectivity and simultaneous TCP communication.

| Connections | IPv4 | IPv6 | Passed | Failed |
|---:|---:|---:|---:|---:|
| 2 | 1 | 1 | 2 | 0 |
| 4 | 2 | 2 | 4 | 0 |
| 8 | 4 | 4 | 8 | 0 |
| 16 | 8 | 8 | 16 | 0 |
| Total | 15 | 15 | 30 | 0 |

Both address families were successfully accepted using a single listening socket.

The server displayed IPv4 clients using IPv4-mapped IPv6 addresses.

These tests document the initial transport validation.

## 13. Application protocol integration tests

The initial application protocol integration tests covered:

| Test | Result |
|---|---|
| IPv4 FILE_INFO_REQ | PASS |
| IPv6 FILE_INFO_REQ | PASS |
| IPv4 SEGMENT_REQ | PASS |
| IPv6 SEGMENT_REQ | PASS |
| Fragmented SEGMENT_REQ | PASS |
| Invalid message type | PASS |
| Invalid payload length | PASS |
| Invalid encrypted payload | PASS |
| Unexpected SEGMENT_END | PASS |
| Zero segment length | PASS |

Total: 10 passed, 0 failed.

The server correctly decrypted the TestFile identifier and decoded the following values:

- Offset: 4096 bytes
- Length: 8192 bytes

These results belong to the initial protocol integration phase. Later testing expanded coverage to file transfers, concurrent clients, error handling and rate limiting.

## 14. Concurrent protocol tests

Sixteen simultaneous TCP connections were established using eight IPv4 and eight IPv6 clients.

Incomplete headers were sent to all clients before transmitting the remaining bytes in reverse connection order.

No premature responses were observed.

All sixteen clients received the expected application protocol response.

Result: 16 passed, 0 failed.

## 15. Interrupted connection test

A client transmitted an incomplete application header and disconnected.

The server remained operational.

All ten application protocol integration tests were successfully repeated after the interruption.

Recovery result: PASS.

## 16. Test scripts

The project contains PowerShell scripts for testing different aspects of server operation:

| Script | Purpose |
|---|---|
| Tests/TestDualStack.ps1 | Initial dual-stack transport testing |
| Tests/TestServerProtocol.ps1 | Application protocol integration testing |
| Tests/TestConcurrentProtocol.ps1 | Concurrent protocol testing |
| Tests/TestConnectionLimit.ps1 | Active connection limit testing |
| Tests/TestRequestTimeout.ps1 | Initial request timeout testing |
| Tests/TestTimeoutServer.ps1 | Server timeout testing |
| Tests/TestAbruptDisconnect.ps1 | Abrupt client disconnection testing |
| Tests/TestStalledTransfer.ps1 | Stalled transfer testing |
| Tests/TestRateLimitIntegration.ps1 | Rate limiting integration testing |
| Tests/TestEndToEnd.ps1 | Complete download testing |

The Echo test script is retained as a record of the initial transport validation. It is not compatible with the current application protocol server.

The current server protocol tests validate actual file metadata and segment transfer responses.

## 17. Current implementation status

The dual-stack server implementation is complete.

Implemented functionality includes:

- Single-socket IPv4 and IPv6 TCP listening.
- Independent client connection handling.
- Application protocol parsing and validation.
- File metadata retrieval and SHA-256 calculation.
- Encrypted file segment transmission.
- Per-connection and global rate limiting.
- Active connection limits.
- Request and transfer timeout handling.
- Interrupted connection recovery.
- Graphical server monitoring.
- Resource cleanup and outgoing buffer management.

The server is integrated with both client applications and supports the complete file download workflow.

## 18. Conclusion

The dual-stack TCP server supports IPv4 and IPv6 clients through a single listening socket.

The implementation provides asynchronous client handling, file access, encrypted segment transmission, rate limiting, timeout handling and connection resource management.

Transport, protocol integration, concurrent communication and subsequent server functionality have been tested through dedicated PowerShell test scripts and the project's regression and integration test suites.

F6 implementation and testing: PASS.