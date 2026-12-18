# Dual-stack TCP Server

## 1. Overview

The FastDownloader server supports IPv4 and IPv6
TCP connections using a single QTcpServer
listening socket.

The server uses an asynchronous event-driven
architecture based on Qt signals and slots.

Multiple clients are handled independently
without requiring a dedicated thread for
each connection.

## 2. Server architecture

| Component | Responsibility |
|---|---|
| main.cpp | Application initialization |
| ConnectionManager | TCP connection management |
| ClientHandler | Individual client communication |
| MessageParser | TCP stream reconstruction |
| Protocol | Message serialization and validation |
| HomophonicCipher | Encryption and decryption |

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
| Tested simultaneous connections | 16 |
| Socket read buffer | 65536 bytes |
| Application read chunk | 8192 bytes |
| Maximum protocol payload | 4096 bytes |

The pending connection limit does not represent
the maximum number of active client connections.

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
    K --> L[HomophonicCipher]
```

## 5. Connection management

The ConnectionManager accepts incoming TCP
connections and creates an independent
ClientHandler for each accepted socket.

Active handlers are stored in a QSet.

Each ClientHandler owns its QTcpSocket and
MessageParser instance.

When a connection is closed, the handler is
removed from the active connection set and
scheduled for deletion using deleteLater().

## 6. Application protocol integration

The server supports reception and validation of:

- FILE_INFO_REQ
- SEGMENT_REQ

The server decrypts the file identifier using
the shared homophonic cipher implementation.

Segment offset and length are decoded as
unsigned 64-bit Big Endian values.

Invalid requests receive an ERROR message.

Valid requests currently receive InternalError
because file access and segment transfer are
scheduled for subsequent implementation phases.

## 7. TCP stream handling

Each connection uses an independent parser.

The parser supports:

- Complete application messages.
- Fragmented headers.
- Fragmented payloads.
- Multiple messages in a TCP stream.
- Invalid header detection.
- Incomplete message detection.

Socket reads are limited to 8192 bytes per call.

The Qt socket receive buffer is limited to
65536 bytes per connection.

## 8. Testing environment

- Date: 18.12.2026
- Qt: 5.12.11
- Compiler: MinGW GCC 7.3.0
- Architecture: 32-bit
- Build configuration: Release
- Operating system: Windows

## 9. Dual-stack transport tests

The initial Echo server was used to verify
IPv4 and IPv6 connectivity and simultaneous
TCP communication.

| Connections | IPv4 | IPv6 | Passed | Failed |
|---:|---:|---:|---:|---:|
| 2 | 1 | 1 | 2 | 0 |
| 4 | 2 | 2 | 4 | 0 |
| 8 | 4 | 4 | 8 | 0 |
| 16 | 8 | 8 | 16 | 0 |
| Total | 15 | 15 | 30 | 0 |

Both address families were successfully
accepted using a single listening socket.

The server displayed IPv4 clients using
IPv4-mapped IPv6 addresses.

## 10. Application protocol integration tests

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

The server correctly decrypted the TestFile
identifier and decoded the following values:

- Offset: 4096 bytes
- Length: 8192 bytes

## 11. Concurrent protocol tests

Sixteen simultaneous TCP connections were
established using eight IPv4 and eight IPv6
clients.

Incomplete headers were sent to all clients
before transmitting the remaining bytes
in reverse connection order.

No premature responses were observed.

All sixteen clients received the expected
application protocol response.

Result: 16 passed, 0 failed.

## 12. Interrupted connection test

A client transmitted an incomplete application
header and disconnected.

The server remained operational.

All ten application protocol integration tests
were successfully repeated after the interruption.

Recovery result: PASS.

## 13. Regression testing

| Test suite | Passed | Failed | Duration |
|---|---:|---:|---:|
| CipherTests | 12 | 0 | 44 ms |
| ProtocolTests | 24 | 0 | 15 ms |
| Total | 36 | 0 | 59 ms |

The total includes four Qt Test initialization
and cleanup checks.

## 14. Test scripts

| Script | Purpose |
|---|---|
| Tests/TestDualStack.ps1 | Initial Echo server testing |
| Tests/TestServerProtocol.ps1 | Protocol integration testing |
| Tests/TestConcurrentProtocol.ps1 | Concurrent protocol testing |

The Echo test script is retained as a record
of the initial transport validation.

It is not compatible with the current
application protocol server.

The protocol test scripts currently expect
InternalError for valid requests and will
require updates after file access is implemented.

## 15. Current limitations

The following functionality will be implemented
during subsequent phases:

- File metadata retrieval.
- File access and segment validation.
- Encrypted file segment transmission.
- Server rate limiting.
- Inactivity timeout handling.
- Active connection resource limits.
- Outgoing buffer management.
- Graphical user interface.

## 16. Conclusion

The dual-stack TCP server architecture has been
implemented and successfully tested.

IPv4 and IPv6 connectivity, concurrent client
communication, protocol parsing, homophonic
decryption and invalid request handling have
been verified.

F6 implementation and testing: PASS.