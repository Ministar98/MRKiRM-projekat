# FastDownloader - IPv4 and IPv6 Client Applications

## 1. Overview

The FastDownloader project provides two TCP client applications:

- IPv4Client: communicates with the server over IPv4.
- IPv6Client: communicates with the server over IPv6.

Both applications use shared client functionality, application protocol definitions, message parsing and homophonic cipher implementation.

The applications support command-line and graphical operating modes.

| Parameter | Value |
|---|---|
| IPv4 server address | 127.0.0.1 |
| IPv6 server address | ::1 |
| TCP server port | 27015 |
| Transport protocol | TCP |
| Language standard | C++11 |

## 2. Client architecture

The client applications share common communication and transfer functionality.

| Component | Responsibility |
|---|---|
| TcpClient | Asynchronous TCP communication |
| ClientApplication | Command-line application workflow |
| QTcpSocket | TCP connection and data transfer |
| QTimer | Connection and inactivity timeout handling |
| MessageParser | Application message reconstruction |
| Protocol | Message serialization and validation |
| HomophonicCipher | Encryption and decryption |
| DownloadManager | Parallel download coordination |
| SegmentManager | Segment planning and reconstruction |
| ServerWindow | Graphical server interface |
| ClientWindow | Graphical client interface |

The IPv4 and IPv6 applications use the same implementation and differ in their configured server address.

```mermaid
flowchart TD
    A[IPv4Client] --> C[Shared Client Modules]
    B[IPv6Client] --> C
    C --> D[ClientApplication]
    C --> E[DownloadManager]
    E --> F[SegmentManager]
    D --> G[TcpClient]
    E --> G
    G --> H[QTcpSocket]
    G --> I[QTimer]
    G --> J[MessageParser]
    J --> K[Protocol]
    K --> L[HomophonicCipher]
    H --> M[Dual-Stack TCP Server]
    F --> N[Temporary Segment Files]
    N --> O[Final Downloaded File]
```

## 3. Client communication

Each TCP connection uses an independent communication handler.

The client establishes a connection, sends an application protocol request and processes the corresponding server response asynchronously.

The client supports:

- File information requests.
- File segment requests.
- Encrypted segment data reception.
- Server error responses.
- Connection and transfer timeout handling.
- Premature disconnection detection.
- Protocol validation.

The initial F7 implementation used one TcpClient instance for one active request. Later phases introduced the download manager and multiple independent connections for parallel file transfers.

## 4. Supported application protocol operations

### File information request

The client sends FILE_INFO_REQ containing an encrypted file identifier.

The expected FILE_INFO_RESP contains:

- File size as an unsigned 64-bit integer.
- SHA-256 hash as 32 raw bytes.

The metadata is used to plan the download and verify the reconstructed file.

### Segment request

The client sends SEGMENT_REQ containing:

- Segment offset.
- Segment length.
- Encrypted file identifier.

The server responds with encrypted SEGMENT_DATA messages, followed by SEGMENT_END.

Received data is decrypted before being written to the corresponding segment output.

A segment is considered complete only after the expected number of bytes has been received and SEGMENT_END has been processed successfully.

## 5. Parallel downloading

The DownloadManager coordinates the complete file download.

The file is divided into multiple non-overlapping segments. Each segment is assigned to an independent TCP connection.

Supported connection counts:

- 1
- 2
- 4
- 8
- 16

The client downloads segments concurrently and stores their data temporarily.

After all segments have completed successfully, they are reconstructed in the correct order.

The resulting file is checked against the SHA-256 hash received from the server.

The client also handles failed and interrupted transfers through the implemented error handling and recovery mechanisms.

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
| Maximum parallel connections | 16 |

The transfer inactivity timeout measures the time without received transfer data, not the total duration of the download.

## 7. Command-line interface

Both client applications support command-line operations.

File information request:

```cmd
IPv4Client.exe info TestFile
IPv6Client.exe info TestFile
```

Segment request:

```cmd
IPv4Client.exe segment TestFile 4096 8192
IPv6Client.exe segment TestFile 4096 8192
```

The clients also support complete file downloading through the implemented download workflow.

The `--gui` option starts the graphical interface.

The file identifier must contain between 1 and 64 English alphabet letters.

The offset must be a valid unsigned 64-bit integer. The segment length must be greater than zero.

## 8. Graphical interface

Both client applications provide a graphical operating mode.

The graphical interface provides access to the download workflow and displays relevant transfer information.

The interface supports:

- Server connection and file selection.
- Download initiation.
- Download progress monitoring.
- Transfer statistics.
- Download completion and error reporting.

The server application also provides a graphical interface for monitoring active connections and configuring server operation.

## 9. Application exit codes

The command-line applications use the following exit codes for request operations:

| Exit code | Description |
|---|---|
| 0 | Successful request |
| 1 | Invalid arguments or request start failure |
| 2 | Server ERROR response |
| 3 | Local, network or protocol failure |

## 10. Error handling

The client applications detect and handle:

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
- Failed or interrupted segment transfers.
- Download reconstruction and integrity verification failures.

The download workflow also includes cleanup of temporary data and protection against replacing the final output with an incomplete download.

## 11. Test environment

- Test date: 18.12.2026.
- Operating system: Windows.
- Qt version: 5.12.11.
- Compiler: GCC 7.3.0, MinGW 32-bit.
- Build configuration: Release.
- Language standard: C++11.

## 12. Initial F7 client integration tests

The following results document the initial client implementation and integration testing.

| Test category | Passed | Failed |
|---|---:|---:|
| Communication with C++ server | 4 | 0 |
| Command-line validation | 7 | 0 |
| Connection refusal | 2 | 0 |
| Transfer inactivity timeout | 2 | 0 |
| Valid simulated responses | 4 | 0 |
| Invalid simulated responses | 6 | 0 |
| Total | 25 | 0 |

Both client applications were successfully compiled and executed.

During F7, the server did not yet provide the complete file transfer functionality. Successful client response handling was therefore tested using a simulated PowerShell TCP server.

These results describe the initial client implementation, not the final server integration.

## 13. Initial valid response tests

Both IPv4 and IPv6 clients successfully received:

- File size: 8 bytes.
- SHA-256 metadata for the string ABCDEFGH.
- Two encrypted data blocks of 4 bytes each.
- SEGMENT_END.
- Total received segment size: 8 bytes.

All four valid response scenarios returned exit code 0.

The decrypted file content was not independently verified on disk during F7. Complete file reconstruction and integrity verification were implemented and tested in later phases.

## 14. Initial invalid response tests

| Scenario | Client | Result |
|---|---|---|
| Incomplete segment | IPv4 | PASS |
| Oversized segment | IPv6 | PASS |
| Invalid cipher codes | IPv4 | PASS |
| Invalid protocol header | IPv6 | PASS |
| Unexpected message | IPv4 | PASS |
| Premature disconnection | IPv6 | PASS |

All six scenarios returned exit code 3.

## 15. Regression testing

The initial regression results were:

| Test module | Passed | Failed |
|---|---:|---:|
| CipherTests | 12 | 0 |
| ProtocolTests | 24 | 0 |
| TestServerProtocol | 10 | 0 |
| TestConcurrentProtocol | 16 | 0 |
| Total | 62 | 0 |

The server successfully handled 16 concurrent IPv4 and IPv6 connections.

Incomplete message headers were correctly handled.

The combined total was 87 successful reported checks, including repeated regression checks and QtTest initialization and cleanup.

These results belong to the initial integration stage. Later phases introduced additional regression, integration, boundary, GUI, rate limiting and long-run tests.

## 16. Test scripts

The project contains PowerShell scripts for validating client and server functionality.

| Script | Purpose |
|---|---|
| TestTimeoutServer.ps1 | Simulates an unresponsive server |
| TestClientResponse.ps1 | Simulates valid and invalid responses |
| TestServerProtocol.ps1 | Server protocol integration tests |
| TestConcurrentProtocol.ps1 | Concurrent connection tests |
| TestEndToEnd.ps1 | Complete download testing |
| TestRateLimitIntegration.ps1 | Rate limiting integration testing |

Additional test scripts cover connection limits, timeout handling, interrupted transfers and recovery.

The complete test suite is executed through `Tests/RunAllTests.ps1`.

## 17. Current implementation status

Both client applications are implemented and integrated with the dual-stack TCP server.

Implemented functionality includes:

- IPv4 and IPv6 TCP communication.
- Shared asynchronous client implementation.
- Application protocol serialization and parsing.
- Homophonic encryption and decryption.
- File metadata retrieval.
- Encrypted segment transfer.
- Parallel downloading using up to 16 connections.
- Temporary segment storage and ordered reconstruction.
- SHA-256 integrity verification.
- Command-line and graphical operating modes.
- Download progress and transfer statistics.
- Timeout handling and error recovery.
- Cleanup of temporary files and interrupted downloads.

The applications support the complete file download workflow.

## 18. Conclusion

The IPv4 and IPv6 client applications provide a shared implementation for communicating with the dual-stack TCP server.

The completed system supports encrypted file transfers, parallel downloading, file reconstruction, integrity verification, graphical and command-line operation, and error recovery.

The initial F7 results document the development of the client communication layer. Subsequent phases extended and tested the complete download workflow.

F7 implementation and testing: PASS.