# FastDownloader - IPv4 and IPv6 Client Applications

## 1. Overview

Phase F7 implements IPv4 and IPv6 TCP client applications
using a shared asynchronous communication module.

Both applications use the same application protocol,
homophonic cipher and message parser.

The applications differ in their server IP addresses:

- IPv4Client: 127.0.0.1
- IPv6Client: ::1
- TCP server port: 27015

## 2. Client architecture

The ClientCommon module contains the shared client logic.

| Component | Responsibility |
|---|---|
| TcpClient | Asynchronous TCP communication |
| ClientApplication | Command-line interface |
| QTcpSocket | TCP connection and data transfer |
| QTimer | Connection and inactivity timeout |
| MessageParser | Application message reconstruction |
| Protocol | Message serialization and validation |
| HomophonicCipher | Encryption and decryption |

```mermaid
flowchart TD
    A[IPv4Client] --> C[ClientApplication]
    B[IPv6Client] --> C
    C --> D[TcpClient]
    D --> E[QTcpSocket]
    D --> F[QTimer]
    D --> G[MessageParser]
    D --> H[Protocol]
    H --> I[HomophonicCipher]
    E --> J[Dual-stack TCP Server]
```

## 3. TcpClient states

| State | Description |
|---|---|
| Idle | Ready for a new request |
| Connecting | Establishing TCP connection |
| WaitingForFileInfo | Waiting for file metadata |
| ReceivingSegment | Receiving segment data |
| Closing | Closing TCP connection |

Each TcpClient instance handles one active request.

Multiple independent instances will be used for
parallel downloading in phase F9.

## 4. Supported operations

### File information request

The client sends FILE_INFO_REQ containing an encrypted
file identifier.

The expected FILE_INFO_RESP contains:

- File size as an unsigned 64-bit integer.
- SHA-256 hash as 32 raw bytes.

### Segment request

The client sends SEGMENT_REQ containing:

- Segment offset.
- Segment length.
- Encrypted file identifier.

The server sends encrypted SEGMENT_DATA messages,
followed by SEGMENT_END.

A segment is considered complete when the received
byte count equals the requested segment length
and SEGMENT_END has been received.

## 5. Client signals

| Signal | Description |
|---|---|
| fileInfoReceived | File metadata received |
| segmentDataReceived | Decrypted data block received |
| segmentCompleted | Segment transfer completed |
| serverErrorReceived | Server ERROR message received |
| requestFailed | Local, network or protocol error |

Data blocks are delivered individually instead of
storing the complete segment in memory.

## 6. Communication parameters

| Parameter | Value |
|---|---|
| TCP port | 27015 |
| Connection timeout | 5000 ms |
| Transfer inactivity timeout | 90000 ms |
| Socket read buffer | 65536 bytes |
| Socket read chunk | 8192 bytes |
| Maximum application payload | 4096 bytes |
| Offset representation | Unsigned 64-bit integer |
| Length representation | Unsigned 64-bit integer |

The transfer timeout measures inactivity rather than
the total duration of a file transfer.

## 7. Command-line interface

IPv4 examples:

    IPv4Client.exe info TestFile
    IPv4Client.exe segment TestFile 4096 8192

IPv6 examples:

    IPv6Client.exe info TestFile
    IPv6Client.exe segment TestFile 4096 8192

The file identifier must contain between 1 and 64
English alphabet letters.

The offset must be a valid unsigned 64-bit integer.
The segment length must be greater than zero.

## 8. Application exit codes

| Exit code | Description |
|---|---|
| 0 | Successful request |
| 1 | Invalid arguments or request start failure |
| 2 | Server ERROR response |
| 3 | Local, network or protocol failure |

## 9. Error handling

The client detects and handles:

- Invalid command-line arguments.
- Invalid file identifiers.
- Invalid numerical arguments.
- Connection refusal.
- Transfer inactivity timeout.
- Invalid protocol headers.
- Invalid encrypted payloads.
- Unexpected application messages.
- Incomplete segments.
- Segment length overflow.
- Premature server disconnection.

Request cancellation is implemented but has not yet
been independently tested.

## 10. Test environment

- Test date: 18.12.2026.
- Operating system: Windows.
- Qt version: 5.12.11.
- Compiler: GCC 7.3.0, MinGW 32-bit.
- Build configuration: Release.
- Language standard: C++11.

## 11. Client integration tests

| Test category | Passed | Failed |
|---|---:|---:|
| Communication with C++ server | 4 | 0 |
| Command-line validation | 7 | 0 |
| Connection refusal | 2 | 0 |
| Transfer inactivity timeout | 2 | 0 |
| Valid simulated responses | 4 | 0 |
| Invalid simulated responses | 6 | 0 |
| Total | 25 | 0 |

Both client applications were successfully compiled
and executed.

The current C++ server returns InternalError for valid
file requests because actual file access and segment
transfer are scheduled for phase F8.

Successful responses were tested using a simulated
PowerShell TCP server.

## 12. Valid response tests

Both IPv4 and IPv6 clients successfully received:

- File size: 8 bytes.
- SHA-256 metadata for the string ABCDEFGH.
- Two encrypted data blocks of 4 bytes each.
- SEGMENT_END.
- Total received segment size: 8 bytes.

All four valid response scenarios returned exit code 0.

The decrypted file content was not independently
verified on disk during this phase.

## 13. Invalid response tests

| Scenario | Client | Result |
|---|---|---|
| Incomplete segment | IPv4 | PASS |
| Oversized segment | IPv6 | PASS |
| Invalid cipher codes | IPv4 | PASS |
| Invalid protocol header | IPv6 | PASS |
| Unexpected message | IPv4 | PASS |
| Premature disconnection | IPv6 | PASS |

All six scenarios returned exit code 3.

## 14. Regression testing

| Test module | Passed | Failed |
|---|---:|---:|
| CipherTests | 12 | 0 |
| ProtocolTests | 24 | 0 |
| TestServerProtocol | 10 | 0 |
| TestConcurrentProtocol | 16 | 0 |
| Total | 62 | 0 |

CipherTests execution time: 36 ms.

ProtocolTests execution time: 6 ms.

The server successfully handled 16 concurrent IPv4
and IPv6 connections.

Incomplete message headers were correctly handled.

The combined total was 87 successful reported checks,
including repeated regression checks and QtTest
initialization and cleanup.

## 15. Test scripts

| Script | Purpose |
|---|---|
| TestTimeoutServer.ps1 | Simulates an unresponsive server |
| TestClientResponse.ps1 | Simulates valid and invalid responses |
| TestServerProtocol.ps1 | Server protocol regression tests |
| TestConcurrentProtocol.ps1 | Concurrent connection tests |

## 16. Current limitations

The following functionality remains for later phases:

- Actual server-side file access.
- Actual encrypted file segment transfer.
- Writing decrypted data to disk.
- Complete file integrity verification.
- Parallel downloading.
- Server bandwidth limiting.
- Graphical user interfaces.
- Configurable remote server addresses.
- Independent connection timeout testing.
- Independent request cancellation testing.
- Additional connection lifecycle and protocol edge cases.

The inactivity timeout was successfully triggered,
but its precise duration was not measured.

Exit codes were not individually recorded for every
command-line validation test.

Delayed unexpected data after a terminal message
requires additional validation.

## 17. Conclusion

Phase F7 is successfully implemented and tested.

Both IPv4 and IPv6 client applications communicate
with the dual-stack TCP server using a shared
asynchronous client implementation.

All executed client scenarios and regression checks
produced the expected results.

Phase status: PASS.